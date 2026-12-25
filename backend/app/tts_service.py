"""
Text-to-speech service using Kokoro-82M.
"""

import httpx
from app.config import KOKORO_TTS_URL


class TTSService:
    def __init__(self):
        self.tts_url = KOKORO_TTS_URL

    async def synthesize(self, text: str) -> str:
        """
        Convert text to speech audio using Kokoro TTS.
        Returns a URL to the generated audio, or empty string on failure.
        """
        if not self.tts_url:
            return ""

        async with httpx.AsyncClient(timeout=60.0) as client:
            try:
                response = await client.post(
                    self.tts_url,
                    json={"text": text},
                )
                response.raise_for_status()
                result = response.json()
                return result.get("audio_url", "")
            except Exception:
                return ""
