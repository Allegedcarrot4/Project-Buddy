"""
Mock LLM provider for local development and testing.

Output is clearly labeled as mock so it cannot be mistaken for real
model output. No external service, API key, or model download is needed.
"""

import asyncio
from typing import List, Dict
from app.providers.llm_provider import LLMProvider, LLMResult


class MockLLMProvider(LLMProvider):
    def __init__(self):
        super().__init__(provider_name="mock")

    async def generate(
        self, messages: List[Dict[str, str]], **kwargs
    ) -> LLMResult:
        """
        Return a fake conversational reply.

        The last user message is echoed back with a canned response,
        marked as mock.
        """
        await asyncio.sleep(0.1)

        user_message = ""
        if messages:
            user_message = messages[-1].get("content", "")

        if not user_message:
            return LLMResult(
                reply="",
                provider=self.provider_name,
                is_mock=True,
                error="No message provided",
            )

        return LLMResult(
            reply=f"[MOCK LLM] I heard you say: '{user_message}'. I'm doing well, thank you!",
            provider=self.provider_name,
            is_mock=True,
        )
