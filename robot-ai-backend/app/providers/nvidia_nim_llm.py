"""
NVIDIA NIM LLM provider for Nemotron 3.5 Super VL 120B.

Access method (verified from NVIDIA API documentation):
- Endpoint: POST https://integrate.api.nvidia.com/v1/chat/completions
- Authentication: Bearer token using NVIDIA_API_KEY environment variable
- Format: OpenAI-compatible chat completions

This is a hosted external inference service. It cannot run on a free
CPU-based Hugging Face Space. It requires:
1. An NVIDIA API key (from build.nvidia.com)
2. Outbound internet access to integrate.api.nvidia.com

Set LLM_PROVIDER=nvidia-nim and NVIDIA_NIM_API_KEY in your environment
to use this provider instead of the mock.
"""

import httpx
from typing import List, Dict, Any

from app.config import (
    NVIDIA_NIM_API_KEY,
    NVIDIA_NIM_MODEL,
    NVIDIA_NIM_BASE_URL,
)
from app.providers.llm_provider import LLMProvider, LLMResult
from app.utils.errors import ConfigurationError, LLMError


class NVIDIANIMProvider(LLMProvider):
    def __init__(self):
        super().__init__(provider_name="nvidia-nim")
        if not NVIDIA_NIM_API_KEY:
            raise ConfigurationError(
                "NVIDIA_NIM_API_KEY is required for the nvidia-nim LLM provider"
            )
        self.api_key = NVIDIA_NIM_API_KEY
        self.model = NVIDIA_NIM_MODEL
        self.base_url = NVIDIA_NIM_BASE_URL.rstrip("/")

    async def generate(
        self, messages: List[Dict[str, str]], **kwargs
    ) -> LLMResult:
        """
        Send a conversation to Nemotron via NVIDIA NIM and return the reply.

        Uses OpenAI-compatible chat completions format.
        """
        url = f"{self.base_url}/chat/completions"
        headers = {
            "Authorization": f"Bearer {self.api_key}",
            "Content-Type": "application/json",
            "Accept": "application/json",
        }

        temperature = kwargs.get("temperature", 1.0)
        top_p = kwargs.get("top_p", 0.95)
        max_tokens = kwargs.get("max_tokens", 200)
        stream = kwargs.get("stream", False)

        payload: Dict[str, Any] = {
            "model": self.model,
            "messages": messages,
            "temperature": temperature,
            "top_p": top_p,
            "max_tokens": max_tokens,
            "stream": stream,
        }

        async with httpx.AsyncClient(timeout=120.0) as client:
            try:
                response = await client.post(url, headers=headers, json=payload)
                response.raise_for_status()
                result = response.json()

                choices = result.get("choices", [])
                if not choices:
                    return LLMResult(
                        reply="",
                        provider=self.provider_name,
                        is_mock=False,
                        error="NVIDIA NIM returned no choices",
                    )

                message = choices[0].get("message", {})
                reply = message.get("content", "")

                return LLMResult(
                    reply=reply,
                    provider=self.provider_name,
                    is_mock=False,
                )
            except httpx.HTTPStatusError as exc:
                detail = exc.response.text if exc.response is not None else str(exc)
                raise LLMError(
                    f"NVIDIA NIM API error ({exc.response.status_code if exc.response else 'unknown'}): {detail}"
                ) from exc
            except Exception as exc:
                raise LLMError(f"NVIDIA NIM provider failed: {exc}") from exc
