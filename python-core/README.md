# JBK LMM Python Core — Qwen2.5-3B-Instruct

Use the model file name `qwen2.5-3b-instruct-q4_k_m.gguf`. The Python runtime expects a locally built `llama-cli` and the model at the paths configured in `configs/qwen2.5-3b-instruct.json`.

This folder contains Qwen-compatible ChatML adapters for the local llama.cpp CLI and the product conversation orchestration. The complete Core 4.7 source remains in the supplied project archive until it is imported into this repository.

Recommended initial settings:
- Context: 2048 tokens
- Temperature: 0.4
- Output: 512 tokens
- CPU/local inference; no hosted API

The Android app is a separate arm64 target and uses the same model file via the in-app GGUF picker. The GGUF is not committed to GitHub or bundled in the APK.
