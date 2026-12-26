"""
Base provider classes for STT, LLM, and TTS.

These define the interface that every provider adapter must implement.
Keeping them separate from concrete implementations lets you swap
providers (e.g. mock -> Hugging Face -> NVIDIA NIM) without changing
the API routes or conversation logic.
"""

from abc import ABC, abstractmethod
from dataclasses import dataclass
from typing import Optional, List, Dict, Any


@dataclass
class STTResult:
    """Result of a speech-to-text transcription."""
    text: str
    provider: str = "unknown"
    is_mock: bool = False
    error: Optional[str] = None


@dataclass
class LLMResult:
    """Result of a language model generation."""
    reply: str
    provider: str = "unknown"
    is_mock: bool = False
    error: Optional[str] = None


@dataclass
class TTSResult:
    """Result of a text-to-speech synthesis."""
    audio: bytes  # raw audio bytes
    format: str = "wav"
    sample_rate: int = 16000
    provider: str = "unknown"
    is_mock: bool = False
    error: Optional[str] = None


class STTProvider(ABC):
    """Abstract base class for speech-to-text providers."""

    def __init__(self, provider_name: str = "stt"):
        self.provider_name = provider_name

    @abstractmethod
    async def transcribe(self, audio_data: bytes, **kwargs) -> STTResult:
        """Transcribe audio bytes into text."""
        ...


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
