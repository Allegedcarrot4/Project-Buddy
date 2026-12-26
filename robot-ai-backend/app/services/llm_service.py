"""
Language model service.

Delegates to a configured LLMProvider (mock or real) and wraps errors
into LLMError so the API layer can return clear responses.
"""

from typing import List, Dict
from app.providers.llm_provider import LLMProvider, LLMResult
from app.utils.errors import LLMError


class LLMService:
    def __init__(self, provider: LLMProvider):
        self.provider = provider

    async def generate(
        self, messages: List[Dict[str, str]], **kwargs
    ) -> LLMResult:
        """
        Generate a reply from a list of conversation messages.

        Returns an LLMResult. On provider failure, raises LLMError.
        """
        try:
            result = await self.provider.generate(messages, **kwargs)
        except Exception as exc:
            raise LLMError(f"LLM provider failed: {exc}") from exc

        if result.error:
            raise LLMError(result.error)
        if not result.reply:
            raise LLMError("LLM returned empty reply")

        return result
