#include <jni.h>
#include <llama.h>

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
std::mutex g_mutex;
llama_model * g_model = nullptr;
llama_context * g_ctx = nullptr;
bool g_backend_ready = false;

std::string from_jstring(JNIEnv * env, jstring value) {
    if (!value) return {};
    const char * chars = env->GetStringUTFChars(value, nullptr);
    if (!chars) return {};
    std::string result(chars);
    env->ReleaseStringUTFChars(value, chars);
    return result;
}

jstring to_jstring(JNIEnv * env, const std::string & value) {
    return env->NewStringUTF(value.c_str());
}

void unload_locked() {
    if (g_ctx) { llama_free(g_ctx); g_ctx = nullptr; }
    if (g_model) { llama_model_free(g_model); g_model = nullptr; }
}
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_status(JNIEnv * env, jobject) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return to_jstring(env, g_model && g_ctx
        ? "Qwen GGUF yuklangan. Offline chat tayyor."
        : "Model tanlanmagan. GGUF faylini tanlang.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_nativeLoadModel(JNIEnv * env, jobject, jstring path_value) {
    std::lock_guard<std::mutex> lock(g_mutex);
    unload_locked();

    const std::string path = from_jstring(env, path_value);
    if (path.empty()) return to_jstring(env, "Model yo‘li bo‘sh.");

    if (!g_backend_ready) {
        llama_backend_init();
        g_backend_ready = true;
    }

    auto model_params = llama_model_default_params();
    model_params.n_gpu_layers = 0; // CPU-first for broad Android compatibility.
    g_model = llama_model_load_from_file(path.c_str(), model_params);
    if (!g_model) return to_jstring(env, "GGUF ochilmadi. Fayl to‘liq va xotira yetarli ekanini tekshiring.");

    auto ctx_params = llama_context_default_params();
    ctx_params.n_ctx = 2048;
    ctx_params.n_batch = 256;
    const int hw = static_cast<int>(std::thread::hardware_concurrency());
    const int threads = std::max(2, std::min(6, hw > 0 ? hw : 4));
    ctx_params.n_threads = threads;
    ctx_params.n_threads_batch = threads;
    g_ctx = llama_init_from_model(g_model, ctx_params);

    if (!g_ctx) {
        llama_model_free(g_model);
        g_model = nullptr;
        return to_jstring(env, "Model ochildi, ammo inference konteksti yaratilmadi.");
    }
    return to_jstring(env, "Qwen2.5-3B-Instruct yuklandi. CPU rejimi, context 2048.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_nativeGenerate(JNIEnv * env, jobject, jstring user_value) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_model || !g_ctx) return to_jstring(env, "Avval GGUF modelini yuklang.");

    const std::string user = from_jstring(env, user_value);
    if (user.empty()) return to_jstring(env, "Xabar bo‘sh.");

    // Qwen2.5-Instruct ChatML conversation format.
    const std::string prompt =
        "<|im_start|>system\n"
        "Sen JBK LMM yordamchisisan. O‘zbek tilida aniq, foydali va xolis javob ber. "
        "Bilmagan narsangni taxmin qilma.<|im_end|>\n"
        "<|im_start|>user\n" + user + "<|im_end|>\n"
        "<|im_start|>assistant\n";

    llama_memory_clear(llama_get_memory(g_ctx), true);
    const llama_vocab * vocab = llama_model_get_vocab(g_model);
    std::vector<llama_token> tokens(prompt.size() + 32);
    int32_t count = llama_tokenize(vocab, prompt.c_str(), static_cast<int32_t>(prompt.size()),
                                   tokens.data(), static_cast<int32_t>(tokens.size()), true, true);
    if (count < 0) {
        tokens.resize(static_cast<size_t>(-count));
        count = llama_tokenize(vocab, prompt.c_str(), static_cast<int32_t>(prompt.size()),
                               tokens.data(), static_cast<int32_t>(tokens.size()), true, true);
    }
    if (count <= 0) return to_jstring(env, "Prompt tokenlarga ajratilmadi.");
    tokens.resize(static_cast<size_t>(count));

    if (tokens.size() + 256 >= llama_n_ctx(g_ctx))
        return to_jstring(env, "Xabar juda uzun. Qisqaroq matn yuboring.");

    llama_batch_ext * batch = llama_batch_ext_init(g_ctx);
    if (!batch) return to_jstring(env, "Inference batch yaratilmadi.");

    int32_t result_code = 0;
    for (const llama_token token : tokens) {
        if (llama_batch_ext_add_token(batch, 0, token) < 0) {
            result_code = -1;
            break;
        }
    }
    if (result_code == 0)
        result_code = llama_process(g_ctx, LLAMA_PROCESS_TYPE_DECODE, batch);
    llama_batch_ext_clear(batch);
    if (result_code != 0) {
        llama_batch_ext_free(batch);
        return to_jstring(env, "Promptni modelga uzatishda xato (decode).");
    }

    auto sampler = llama_sampler_chain_init(llama_sampler_chain_default_params());
    llama_sampler_chain_add(sampler, llama_sampler_init_top_k(40));
    llama_sampler_chain_add(sampler, llama_sampler_init_top_p(0.9f, 1));
    llama_sampler_chain_add(sampler, llama_sampler_init_temp(0.7f));
    llama_sampler_chain_add(sampler, llama_sampler_init_dist(LLAMA_DEFAULT_SEED));

    std::string answer;
    answer.reserve(2048);
    for (int i = 0; i < 256; ++i) {
        const llama_token token = llama_sampler_sample(sampler, g_ctx, -1);
        if (llama_vocab_is_eog(vocab, token)) break;

        char piece[512];
        const int32_t piece_size = llama_token_to_piece(vocab, token, piece, sizeof(piece), 0, true);
        if (piece_size > 0) answer.append(piece, static_cast<size_t>(piece_size));

        llama_batch_ext_clear(batch);
        if (llama_batch_ext_add_token(batch, 0, token) < 0 ||
            llama_process(g_ctx, LLAMA_PROCESS_TYPE_DECODE, batch) != 0) break;
    }

    llama_sampler_free(sampler);
    llama_batch_ext_free(batch);
    return to_jstring(env, answer.empty() ? "Model javob qaytara olmadi." : answer);
}

extern "C" JNIEXPORT void JNICALL
Java_com_jbk_lmm_NativeBridge_nativeUnload(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> lock(g_mutex);
    unload_locked();
}
