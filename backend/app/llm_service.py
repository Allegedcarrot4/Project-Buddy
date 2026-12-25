"""
Language model service using NVIDIA Nemotron 3.5 Super VL 120B via NVIDIA NIM.
"""

import httpx
from app.config import NVIDIA_NIM_API_KEY, NVIDIA_NIM_MODEL, NVIDIA_NIM_BASE_URL


class LLMService:
    def __init__(self):
        self.api_key = NVIDIA_NIM_API_KEY
        self.model = NVIDIA_NIM_MODEL
        self.base_url = NVIDIA_NIM_BASE_URL

    async def generate_response(self, user_text: str) -> str:
        """
        Send user text to Nemotron LLM and return the AI response.
        Returns the response text, or empty string on failure.
        """
        if not self.api_key:
            return ""

        url = f"{self.base_url}/chat/completions"
        headers = {
            "Authorization": f"Bearer {self.api_key}",
            "Content-Type": "application/json",
        }
        payload = {
            "model": self.model,
            "messages": [
                {"role": "system", "content": "You are a helpful AI companion robot. Keep responses concise and suitable for text-to-speech."},
                {"role": "user", "content": user_text},
            ],
            "temperature": 0.7,
            "max_tokens": 200,
        }

        async with httpx.AsyncClient(timeout=60.0) as client:
            try:
                response = await client.post(url, headers=headers, json=payload)
                response.raise_for_status()
                result = response.json()
                # Extract response text from NVIDIA NIM format
                if "choices" in result and len(result["choices"]) > 0:
                    return result["choices"][0]["message"]["content"]
                return ""
            except Exception:
                return ""
