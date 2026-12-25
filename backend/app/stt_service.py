"""
Speech-to-text service using NVIDIA Parakeet TDT 0.6B v3 via Hugging Face.
"""

import httpx
from app.config import HUGGINGFACE_API_KEY, HUGGINGFACE_PARAKEET_MODEL


class STTService:
    def __init__(self):
        self.api_key = HUGGINGFACE_API_KEY
        self.model = HUGGINGFACE_PARAKEET_MODEL
        self.base_url = "https://api-inference.huggingface.co/models/"

    async def transcribe(self, audio_data: bytes) -> str:
        """
        Transcribe audio data to text using Parakeet STT.
        Returns the transcribed text, or empty string on failure.
        """
        if not self.api_key:
            return ""

        url = f"{self.base_url}{self.model}"
        headers = {"Authorization": f"Bearer {self.api_key}"}

        async with httpx.AsyncClient(timeout=60.0) as client:
            try:
                response = await client.post(url, headers=headers, content=audio_data)
                response.raise_for_status()
                result = response.json()
                # Hugging Face ASR returns {"text": "..."}
                if isinstance(result, dict) and "text" in result:
                    return result["text"]
                return str(result)
            except Exception:
                return ""
