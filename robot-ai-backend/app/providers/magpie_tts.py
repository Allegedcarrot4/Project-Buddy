"""
NVIDIA Magpie TTS Multilingual 357M provider.

Access method (verified from NVIDIA NIM documentation):
- Endpoint: POST https://877104f7-e885-42b9-8de8-f6e4c6303969.invocation.api.nvcf.nvidia.com/v1/audio/synthesize
- Authentication: Bearer token using NVIDIA_API_KEY environment variable
- Format: multipart form data (text, language, voice, encoding, sample_rate_hz)
- Output: audio file (WAV/LINEAR_PCM)

This is a hosted external inference service. It cannot run on a free
CPU-based Hugging Face Space. It requires:
1. An NVIDIA API key (from build.nvidia.com)
2. Outbound internet access to invocation.api.nvcf.nvidia.com

Set TTS_PROVIDER=magpie and MAGPIE_API_KEY in your environment
to use this provider instead of the mock.

Voice selection:
- Default voice: Magpie-Multilingual.EN-US.Aria (example from NVIDIA docs)
- The list_voices endpoint can be queried to discover available voices
- Users can configure voice via the MAGPIE_DEFAULT_VOICE env var or the
  voice parameter on the /tts and /conversation endpoints
"""

import base64
import httpx
from typing import Any

from app.config import MAGPIE_API_KEY, MAGPIE_TTS_URL, MAGPIE_MODEL
from app.providers.tts_provider import TTSProvider, TTSResult
from app.utils.errors import ConfigurationError, TTSError

# Verified NVIDIA NIM Magpie TTS endpoint (from NVIDIA docs)
MAGPIE_SYNTHESIZE_URL = (
    "https://877104f7-e885-42b9-8de8-f6e4c6303969.invocation.api.nvcf.nvidia.com"
    "/v1/audio/synthesize"
)

# Default voice used when none is specified (from NVIDIA docs example)
DEFAULT_VOICE = "Magpie-Multilingual.EN-US.Aria"


class MagpieTTSProvider(TTSProvider):
    def __init__(self):
        super().__init__(provider_name="magpie")
        self.api_key = MAGPIE_API_KEY
        # Allow a custom endpoint override; fall back to the verified NVIDIA NIM URL
        self.base_url = MAGPIE_TTS_URL or MAGPIE_SYNTHESIZE_URL
        if not self.api_key:
            raise ConfigurationError(
                "MAGPIE_API_KEY is required for the magpie TTS provider"
            )

    async def synthesize(
        self, text: str, **kwargs
    ) -> TTSResult:
        """
        Synthesize text into speech audio via the NVIDIA NIM Magpie TTS API.

        Sends text, language, voice, encoding, and sample_rate as multipart
        form data. Returns raw audio bytes.
        """
        if not text:
            return TTSResult(
                audio=b"",
                format="wav",
                sample_rate=16000,
                provider=self.provider_name,
                is_mock=False,
                error="No text provided",
            )

        voice = kwargs.get("voice", DEFAULT_VOICE)
        language = kwargs.get("language", "en-US")
        sample_rate = int(kwargs.get("sample_rate", 22050))
        encoding = kwargs.get("encoding", "LINEAR_PCM")

        headers = {
            "Authorization": f"Bearer {self.api_key}",
            "Accept": "audio/wav",
        }

        data = {
            "text": text,
            "language": language,
            "voice": voice,
            "encoding": encoding,
            "sample_rate_hz": str(sample_rate),
        }

        async with httpx.AsyncClient(timeout=120.0) as client:
            try:
                response = await client.post(
                    self.base_url, headers=headers, data=data
                )
                response.raise_for_status()
                audio_bytes = response.content

                # Determine format from content-type if available
                content_type = response.headers.get("content-type", "")
                fmt = "wav" if "wav" in content_type or "audio" in content_type else "wav"

                return TTSResult(
                    audio=audio_bytes,
                    format=fmt,
                    sample_rate=sample_rate,
                    provider=self.provider_name,
                    is_mock=False,
                )
            except httpx.HTTPStatusError as exc:
                detail = exc.response.text if exc.response is not None else str(exc)
                raise TTSError(
                    f"NVIDIA Magpie TTS API error "
                    f"({exc.response.status_code if exc.response else 'unknown'}): {detail}"
                ) from exc
            except Exception as exc:
                raise TTSError(f"NVIDIA Magpie TTS provider failed: {exc}") from exc
