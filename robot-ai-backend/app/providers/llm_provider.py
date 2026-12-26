"""
Base provider classes for LLM (language model) providers.

Defines the interface that every LLM provider adapter must implement.
"""

from abc import ABC, abstractmethod
from dataclasses import dataclass
from typing import List, Dict, Any


@dataclass
class LLMResult:
    """Result of a language model generation."""
    reply: str
    provider: str = "unknown"
    is_mock: bool = False
    error: Any = None


class LLMProvider(ABC):
    """Abstract base class for language model providers."""

    def __init__(self, provider_name: str = "llm"):
        self.provider_name = provider_name

    @abstractmethod
    async def generate(
        self, messages: List[Dict[str, str]], **kwargs
    ) -> LLMResult:
        """Generate a reply from a list of conversation messages."""
        ...
