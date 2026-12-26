"""
Provider factory.

Creates STT, LLM, and TTS provider instances based on configuration.
Only mock providers exist in Stage 3; real providers are added in
Stages 4-6 without changing this factory's interface for the mock case.
"""

from app.config import (
    STT_PROVIDER,
    LLM_PROVIDER,
    TTS_PROVIDER,
    HUGGINGFACE_API_KEY,
    NVIDIA_NIM_API_KEY,
    MAGPIE_API_KEY,
    MAGPIE_TTS_URL,
)
from app.providers.mock_stt import MockSTTProvider
from app.providers.mock_llm import MockLLMProvider
from app.providers.mock_tts import MockTTSProvider
from app.providers.nvidia_nim_llm import NVIDIANIMProvider
from app.providers.hf_stt import HuggingFaceSTTProvider
from app.providers.magpie_tts import MagpieTTSProvider
from app.utils.errors import ConfigurationError


def create_stt_provider():
    """Create and return the configured STT provider."""
    if STT_PROVIDER == "mock":
        return MockSTTProvider()
    if STT_PROVIDER == "hf":
        if not HUGGINGFACE_API_KEY:
            raise ConfigurationError(
                "STT_PROVIDER is 'hf' but HUGGINGFACE_API_KEY is not set"
            )
        return HuggingFaceSTTProvider()
    raise ConfigurationError(f"Unknown STT_PROVIDER: {STT_PROVIDER}")


def create_llm_provider():
    """Create and return the configured LLM provider."""
    if LLM_PROVIDER == "mock":
        return MockLLMProvider()
    if LLM_PROVIDER == "nvidia-nim":
        if not NVIDIA_NIM_API_KEY:
            raise ConfigurationError(
                "LLM_PROVIDER is 'nvidia-nim' but NVIDIA_NIM_API_KEY is not set"
            )
        return NVIDIANIMProvider()
    raise ConfigurationError(f"Unknown LLM_PROVIDER: {LLM_PROVIDER}")


def create_tts_provider():
    """Create and return the configured TTS provider."""
    if TTS_PROVIDER == "mock":
        return MockTTSProvider()
    if TTS_PROVIDER == "magpie":
        if not MAGPIE_API_KEY and not MAGPIE_TTS_URL:
            raise ConfigurationError(
                "TTS_PROVIDER is 'magpie' but neither MAGPIE_API_KEY "
                "nor MAGPIE_TTS_URL is set"
            )
        return MagpieTTSProvider()
    raise ConfigurationError(f"Unknown TTS_PROVIDER: {TTS_PROVIDER}")
