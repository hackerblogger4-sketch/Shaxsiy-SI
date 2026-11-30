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

void unload_locked() {
    if (g_ctx) { llama_free(g_ctx); g_ctx = nullptr; }
    if (g_model) { llama_model_free(g_model); g_model = nullptr; }
}

jstring to_jstring(JNIEnv * env, const std::string & value) {
    return env->NewStringUTF(value.c_str());
}
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_status(JNIEnv * env, jobject) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return to_jstring(env, g_model && g_ctx
        ? "Qwen GGUF runtime tayyor."
        : "Model tanlanmagan. Qwen GGUF faylini tanlang.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_nativeLoadModelFd(JNIEnv * env, jobject, jint fd) {
    std::lock_guard<std::mutex> lock(g_mutex);
    unload_locked();

    if (fd < 0) return to_jstring(env, "Xato: model fayl deskriptori yaroqsiz.");

    if (!g_backend_ready) {
        llama_backend_init();
        g_backend_ready = true;
    }

    const std::string model_path = "/proc/self/fd/" + std::to_string(fd);
    auto model_params = llama_model_default_params();
    model_params.n_gpu_layers = 0; // Portable CPU-first Android path.

    g_model = llama_model_load_from_file(model_path.c_str(), model_params);
    if (!g_model) return to_jstring(env, "Model ochilmadi. GGUF faylini va xotira yetarliligini tekshiring.");

    auto ctx_params = llama_context_default_params();
    ctx_params.n_ctx = 2048;
    ctx_params.n_batch = 256;
    const int threads = std::max(2, std::min(6, static_cast<int>(std::thread::hardware_concurrency())));
    ctx_params.n_threads = threads;
    ctx_params.n_threads_batch = threads;

    g_ctx = llama_init_from_model(g_model, ctx_params);
    if (!g_ctx) {
        llama_model_free(g_model);
        g_model = nullptr;
        return to_jstring(env, "Model yuklandi, lekin inference konteksti yaratilmadi.");
    }

    return to_jstring(env, "Qwen2.5-3B-Instruct GGUF muvaffaqiyatli yuklandi (CPU, context=2048).");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_nativeGenerate(JNIEnv * env, jobject, jstring user_text) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_model || !g_ctx) return to_jstring(env, "Avval GGUF modelini tanlang.");

    const std::string user = from_jstring(env, user_text);
    if (user.empty()) return to_jstring(env, "Xabar bo‘sh.");

    // Qwen2.5-Instruct uses the ChatML message format.
    const std::string prompt =
        "<|im_start|>system\n"
        "Sen JBK LMM yordamchisisan. O‘zbek tilida aniq, foydali va xolis javob ber. "
        "Bilmagan narsangni taxmin qilma.<|im_end|>\n"
        "<|im_start|>user\n" + user + "<|im_end|>\n"
        "<|im_start|>assistant\n";

    llama_memory_clear(llama_get_memory(g_ctx), true);
    const llama_vocab * vocab = llama_model_get_vocab(g_model);
    std::vector<llama_token> tokens(prompt.size() + 32);
    int32_t token_count = llama_tokenize(
        vocab, prompt.c_str(), static_cast<int32_t>(prompt.size()),
        tokens.data(), static_cast<int32_t>(tokens.size()), true, true
    );
    if (token_count < 0) {
        tokens.resize(static_cast<size_t>(-token_count));
        token_count = llama_tokenize(
            vocab, prompt.c_str(), static_cast<int32_t>(prompt.size()),
            tokens.data(), static_cast<int32_t>(tokens.size()), true, true
        );
    }
    if (token_count <= 0) return to_jstring(env, "Prompt tokenlarga ajratilmadi.");
    tokens.resize(static_cast<size_t>(token_count));

    const uint32_t context_size = llama_n_ctx(g_ctx);
    if (tokens.size() + 256 >= context_size)
        return to_jstring(env, "Xabar juda uzun. Qisqaroq matn yuboring.");

    for (size_t offset = 0; offset < tokens.size();) {
        const size_t count = std::min<size_t>(256, tokens.size() - offset);
        llama_batch batch = llama_batch_get_one(tokens.data() + offset, static_cast<int32_t>(count));
        if (llama_decode(g_ctx, batch) != 0)
            return to_jstring(env, "Promptni modelga uzatishda xato yuz berdi.");
        offset += count;
    }

    auto sampler_params = llama_sampler_chain_default_params();
    llama_sampler * sampler = llama_sampler_chain_init(sampler_params);
    llama_sampler_chain_add(sampler, llama_sampler_init_top_k(40));
    llama_sampler_chain_add(sampler, llama_sampler_init_top_p(0.9f, 1));
    llama_sampler_chain_add(sampler, llama_sampler_init_temp(0.7f));
    llama_sampler_chain_add(sampler, llama_sampler_init_dist(LLAMA_DEFAULT_SEED));

    std::string answer;
    answer.reserve(2048);
    for (int i = 0; i < 256; ++i) {
        const llama_token token = llama_sampler_sample(sampler, g_ctx, -1);
        if (llama_vocab_is_eog(vocab, token)) break;

        char piece[256];
        const int32_t piece_size = llama_token_to_piece(vocab, token, piece, sizeof(piece), 0, true);
        if (piece_size > 0) answer.append(piece, static_cast<size_t>(piece_size));

        llama_batch batch = llama_batch_get_one(const_cast<llama_token *>(&token), 1);
        if (llama_decode(g_ctx, batch) != 0) break;
    }
    llama_sampler_free(sampler);
    return to_jstring(env, answer.empty() ? "Model javob qaytara olmadi." : answer);
}

extern "C" JNIEXPORT void JNICALL
Java_com_jbk_lmm_NativeBridge_nativeUnload(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> lock(g_mutex);
    unload_locked();
}
