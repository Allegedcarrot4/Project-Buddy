"""
Mock TTS provider for local development and testing.

Output is clearly labeled as mock so it cannot be mistaken for real
model output. Returns a small valid silent WAV file so the audio pipeline
can be tested end-to-end without an external TTS service.
"""

import asyncio
import io
import wave
from typing import Optional
from app.providers.tts_provider import TTSProvider, TTSResult


def _make_silent_wav(sample_rate: int = 16000, duration_ms: int = 500) -> bytes:
    """Create a small silent WAV file in memory."""
    num_samples = int(sample_rate * duration_ms / 1000)
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as wf:
        wf.setnchannels(1)  # mono
        wf.setsampwidth(2)  # 16-bit
        wf.setframerate(sample_rate)
        wf.writeframes(b"\x00\x00" * num_samples)
    return buffer.getvalue()


class MockTTSProvider(TTSProvider):
    def __init__(self):
        super().__init__(provider_name="mock")

    async def synthesize(
        self, text: str, **kwargs
    ) -> TTSResult:
        """
        Return a small silent WAV file marked as mock.

        In a real provider this would call a TTS model and return the
        generated audio. Here we return silence so the pipeline can be
        tested without an external service.
        """
        await asyncio.sleep(0.1)

        voice = kwargs.get("voice", "Sofia")
        language = kwargs.get("language", "en")
        sample_rate = int(kwargs.get("sample_rate", 16000))

        if not text:
            return TTSResult(
                audio=b"",
                format="wav",
                sample_rate=sample_rate,
                provider=self.provider_name,
                is_mock=True,
                error="No text provided",
            )

        audio = _make_silent_wav(sample_rate=sample_rate)

        return TTSResult(
            audio=audio,
            format="wav",
            sample_rate=sample_rate,
            provider=self.provider_name,
            is_mock=True,
        )
