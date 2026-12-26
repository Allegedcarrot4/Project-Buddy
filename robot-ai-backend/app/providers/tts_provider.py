"""
Base provider classes for TTS (text-to-speech) providers.

Defines the interface that every TTS provider adapter must implement.
"""

from abc import ABC, abstractmethod
from dataclasses import dataclass


@dataclass
class TTSResult:
    """Result of a text-to-speech synthesis."""
    audio: bytes  # raw audio bytes
    format: str = "wav"
    sample_rate: int = 16000
    provider: str = "unknown"
    is_mock: bool = False
    error: Any = None


class TTSProvider(ABC):
    """Abstract base class for text-to-speech providers."""

    def __init__(self, provider_name: str = "tts"):
        self.provider_name = provider_name

    @abstractmethod
    async def synthesize(
        self, text: str, **kwargs
    ) -> TTSResult:
        """Synthesize text into audio bytes."""
        ...
