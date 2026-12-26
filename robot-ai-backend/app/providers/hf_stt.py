"""
Hugging Face Inference API STT provider for NVIDIA Parakeet TDT 0.6B v3.

Access method (verified from Hugging Face model page):
- Endpoint: POST https://api-inference.huggingface.co/models/nvidia/parakeet-tdt-0.6b-v3
- Authentication: Bearer token using HUGGINGFACE_API_KEY environment variable
- Input: 16kHz mono WAV or FLAC audio (raw bytes)
- Output: JSON {"text": "..."}

This is a hosted external inference service. It cannot run efficiently on a
free CPU-based Hugging Face Space. It requires:
1. A Hugging Face API key (from huggingface.co/settings/tokens)
2. Outbound internet access to api-inference.huggingface.co

Set STT_PROVIDER=hf and HUGGINGFACE_API_KEY in your environment
to use this provider instead of the mock.
"""

import httpx
from typing import Any

from app.config import (
    HUGGINGFACE_API_KEY,
    HUGGINGFACE_PARAKEET_MODEL,
    HUGGINGFACE_BASE_URL,
)
from app.providers.stt_provider import STTProvider, STTResult
from app.utils.errors import ConfigurationError, STTError


class HuggingFaceSTTProvider(STTProvider):
    def __init__(self):
        super().__init__(provider_name="huggingface")
        if not HUGGINGFACE_API_KEY:
            raise ConfigurationError(
                "HUGGINGFACE_API_KEY is required for the huggingface STT provider"
            )
        self.api_key = HUGGINGFACE_API_KEY
        self.model = HUGGINGFACE_PARAKEET_MODEL
        self.base_url = HUGGINGFACE_BASE_URL.rstrip("/")

    async def transcribe(self, audio_data: bytes, **kwargs) -> STTResult:
        """
        Transcribe audio bytes to text via the Hugging Face Inference API.

        Sends raw WAV/FLAC audio as the request body. Returns an STTResult.
        """
        url = f"{self.base_url}{self.model}"
        headers = {
            "Authorization": f"Bearer {self.api_key}",
            "Content-Type": "audio/wav",
        }

        sample_rate = kwargs.get("sample_rate", 16000)

        async with httpx.AsyncClient(timeout=120.0) as client:
            try:
                response = await client.post(
                    url, headers=headers, content=audio_data
                )
                response.raise_for_status()
                result = response.json()

                # Hugging Face ASR returns {"text": "..."}
                if isinstance(result, dict) and "text" in result:
                    text = result["text"]
                else:
                    text = str(result)

                return STTResult(
                    text=text,
                    provider=self.provider_name,
                    is_mock=False,
                )
            except httpx.HTTPStatusError as exc:
                detail = exc.response.text if exc.response is not None else str(exc)
                raise STTError(
                    f"Hugging Face API error "
                    f"({exc.response.status_code if exc.response else 'unknown'}): {detail}"
                ) from exc
            except Exception as exc:
                raise STTError(f"Hugging Face STT provider failed: {exc}") from exc
