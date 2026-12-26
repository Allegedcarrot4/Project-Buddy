"""
Mock STT provider for local development and testing.

Output is clearly labeled as mock so it cannot be mistaken for real
model output. No external service, API key, or model download is needed.
"""

import asyncio
from app.providers.stt_provider import STTProvider, STTResult


class MockSTTProvider(STTProvider):
    def __init__(self):
        super().__init__(provider_name="mock")

    async def transcribe(self, audio_data: bytes, **kwargs) -> STTResult:
        """
        Return a fake transcription.

        In a real provider this would send audio to a speech recognition
        model. Here we return a canned response marked as mock.
        """
        # Simulate a small amount of processing time
        await asyncio.sleep(0.1)

        if not audio_data or len(audio_data) < 100:
            return STTResult(
                text="",
                provider=self.provider_name,
                is_mock=True,
                error="Audio data too small to transcribe",
            )

        sample_rate = kwargs.get("sample_rate", 16000)

        return STTResult(
            text="[MOCK STT] Hello, how are you?",
            provider=self.provider_name,
            is_mock=True,
        )
