# JBK LMM 4.7

Local-first AI project. Android target is configured for the external GGUF model:

`qwen2.5-3b-instruct-q4_k_m.gguf`

Open the `jbk-lmm-rebuild` branch for the Android Gradle project and GitHub Actions APK build workflow.

The GGUF model is intentionally not committed or packaged inside the APK. Choose it from device storage in the app. Android currently runs a single-turn, CPU-first Qwen inference path through llama.cpp; Python Core 4.7 and its memory/RAG/learning services are a separate runtime and are not yet wired into the Android UI.

Build details and constraints: [android/README.md](android/README.md).
