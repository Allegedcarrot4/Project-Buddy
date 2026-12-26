"""
Text-to-speech service.

Delegates to a configured TTSProvider (mock or real) and wraps errors
into TTSError so the API layer can return clear responses.
"""

from app.providers.tts_provider import TTSProvider, TTSResult
from app.utils.errors import TTSError


class TTSService:
    def __init__(self, provider: TTSProvider):
        self.provider = provider

    async def synthesize(
        self, text: str, **kwargs
    ) -> TTSResult:
        """
        Synthesize text into audio bytes.

        Returns a TTSResult. On provider failure, raises TTSError.
        """
        try:
            result = await self.provider.synthesize(text, **kwargs)
        except Exception as exc:
            raise TTSError(f"TTS provider failed: {exc}") from exc

        if result.error:
            raise TTSError(result.error)
        if not result.audio:
            raise TTSError("TTS returned empty audio")

        return result
