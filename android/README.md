# JBK LMM Android build scaffold

Configured for a reproducible debug APK build.

## Requirements
- JDK 17
- Android SDK Platform 35 and Build-Tools 35.x
- CMake 3.22.1
- Gradle 8.7

## Build
From the repository root:
```bash
gradle -p android assembleDebug
```
APK: `android/app/build/outputs/apk/debug/app-debug.apk`

GitHub Actions builds this APK on pushes to `main` or `jbk-lmm-rebuild` and uploads artifact `jbk-lmm-debug-apk`.

## Current limitation
This is a buildable Android shell with a JNI/CMake placeholder. It does **not** yet load GGUF files or run llama.cpp inference. The Python LMM core, GGUF model picker, Android Storage Access Framework integration, native llama.cpp build, and on-device inference tests still need integration before this can be called the complete offline LMM app.
