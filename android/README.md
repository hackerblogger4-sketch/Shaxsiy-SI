# JBK LMM 4.7 — Android / Qwen2.5-3B

Android arm64 build uses the llama.cpp C API, pinned at commit `b12776`.

## Model
Select this external model in the app's file picker:

`qwen2.5-3b-instruct-q4_k_m.gguf`

The model is copied to the app-private files directory before loading. It is not bundled in the APK and is not stored in this repository. Initial inference settings are CPU-only, context 2048, maximum 256 generated tokens. Actual speed and memory use depend on the phone.

## Build requirements
- JDK 17
- Android SDK Platform 35 / Build Tools 35.0.0
- NDK 27.2.12479018
- CMake 3.22.1
- Gradle 8.7
- arm64-v8a target

## Build
```bash
gradle -p android assembleDebug
```

APK output: `android/app/build/outputs/apk/debug/app-debug.apk`

GitHub Actions builds the APK and uploads the artifact `jbk-lmm-qwen25-3b-debug-apk`.

## Scope and limitations
This Android target currently provides a minimal single-turn Qwen ChatML inference screen. It does not yet connect the Python Core's SQLite memory, RAG, learning pipeline, multimodal document ingestion, or multi-turn chat history. Those remain separate integration tasks. Image understanding needs a separate compatible vision model and mmproj; this text-only Qwen GGUF is not a vision model.
