"""
Speech-to-text service.

Delegates to a configured STTProvider (mock or real) and wraps errors
into STTError so the API layer can return clear responses.
"""

from app.providers.stt_provider import STTProvider, STTResult
from app.utils.errors import STTError


class STTService:
    def __init__(self, provider: STTProvider):
        self.provider = provider

    async def transcribe(self, audio_data: bytes, **kwargs) -> STTResult:
        """
        Transcribe audio bytes into text.

        Returns an STTResult. On provider failure, raises STTError.
        """
        try:
            result = await self.provider.transcribe(audio_data, **kwargs)
        except Exception as exc:
            raise STTError(f"STT provider failed: {exc}") from exc

        if result.error:
            raise STTError(result.error)
        if not result.text:
            raise STTError("STT returned empty transcription")

        return result
