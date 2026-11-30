import os
import subprocess


class LocalLLM:
    """Bounded llama.cpp CLI adapter configured for Qwen2.5-Instruct ChatML."""

    def __init__(self, cli, model, context=2048):
        self.cli = os.path.expanduser(cli)
        self.model = os.path.expanduser(model)
        self.context = max(512, min(int(context), 32768))

    def available(self):
        return os.path.isfile(self.cli) and os.path.isfile(self.model)

    def health(self):
        return {
            "available": self.available(),
            "engine": "llama.cpp",
            "model": self.model,
            "chat_format": "Qwen2.5-Instruct ChatML",
            "context": self.context,
        }

    @staticmethod
    def _chatml(prompt):
        prompt = prompt.strip()
        if "<|im_start|>" in prompt:
            return prompt
        return (
            "<|im_start|>system\n"
            "Sen JBK LMM yordamchisisan. O‘zbek tilida aniq va xolis javob ber. "
            "Kontekstdagi xotirani dalil sifatida ishlat, noma'lum ma'lumotni to'qima. "
            "Xavfsiz va foydali javob ber.<|im_end|>\n"
            f"<|im_start|>user\n{prompt}<|im_end|>\n"
            "<|im_start|>assistant\n"
        )

    def generate(self, prompt, n=512, t=0.4, timeout=120):
        if not isinstance(prompt, str) or not prompt.strip():
            return "[LLM_INVALID_INPUT] Prompt bo‘sh yoki noto‘g‘ri."
        if not self.available():
            return "[LLM_NOT_AVAILABLE] llama.cpp CLI yoki Qwen GGUF topilmadi."

        chat_prompt = self._chatml(prompt)[:120000]
        try:
            proc = subprocess.run(
                [
                    self.cli, "-m", self.model, "-p", chat_prompt, "-no-cnv",
                    "-c", str(self.context),
                    "-n", str(max(1, min(int(n), 4096))),
                    "--temp", str(max(0.0, min(float(t), 2.0))),
                ],
                capture_output=True,
                text=True,
                timeout=max(1, int(timeout)),
                check=False,
            )
        except subprocess.TimeoutExpired:
            return "[LLM_TIMEOUT] Model javobi vaqt chegarasidan oshdi."
        except (OSError, ValueError, TypeError) as exc:
            return f"[LLM_ERROR] {exc}"

        output = (proc.stdout or "").strip()
        if output.startswith(chat_prompt):
            output = output[len(chat_prompt):].lstrip()
        if proc.returncode != 0:
            detail = (proc.stderr or output or f"exit code {proc.returncode}").strip()
            return f"[LLM_ERROR] {detail[:1200]}"
        if not output:
            detail = (proc.stderr or "").strip()
            return f"[LLM_EMPTY] Model bo‘sh javob qaytardi.{(' ' + detail[:500]) if detail else ''}"
        return output
