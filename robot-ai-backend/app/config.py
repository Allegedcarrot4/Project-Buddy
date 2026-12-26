"""
Backend configuration module.

Loads environment variables from a .env file (local development) or from
the environment (Hugging Face Spaces / production). Never hardcodes secrets.
"""

import os
from dotenv import load_dotenv

load_dotenv()

# ---------------------------------------------------------------------------
# Server
# ---------------------------------------------------------------------------
BACKEND_HOST = os.getenv("BACKEND_HOST", "0.0.0.0")
BACKEND_PORT = int(os.getenv("BACKEND_PORT", "8000"))

API_VERSION = "0.1.0"
API_TITLE = "Pocket AI Companion Backend"

# ---------------------------------------------------------------------------
# Provider selection
# Each provider can be "mock" (no external service needed) or a real provider.
# ---------------------------------------------------------------------------
STT_PROVIDER = os.getenv("STT_PROVIDER", "mock")
LLM_PROVIDER = os.getenv("LLM_PROVIDER", "mock")
TTS_PROVIDER = os.getenv("TTS_PROVIDER", "mock")

# ---------------------------------------------------------------------------
# STT (Speech-to-Text) - NVIDIA Parakeet TDT 0.6B v3 via Hugging Face
# ---------------------------------------------------------------------------
HUGGINGFACE_API_KEY = os.getenv("HUGGINGFACE_API_KEY", "")
HUGGINGFACE_PARAKEET_MODEL = os.getenv(
    "HUGGINGFACE_PARAKEET_MODEL", "nvidia/parakeet-tdt-0.6b-v3"
)
HUGGINGFACE_BASE_URL = os.getenv(
    "HUGGINGFACE_BASE_URL", "https://api-inference.huggingface.co/models/"
)

# ---------------------------------------------------------------------------
# LLM (Language Model) - NVIDIA Nemotron 3.5 Super VL 120B via NVIDIA NIM
# ---------------------------------------------------------------------------
NVIDIA_NIM_API_KEY = os.getenv("NVIDIA_NIM_API_KEY", "")
NVIDIA_NIM_MODEL = os.getenv(
    "NVIDIA_NIM_MODEL", "nvidia/nemotron-3.5-super-vl-120b-a12b"
)
NVIDIA_NIM_BASE_URL = os.getenv(
    "NVIDIA_NIM_BASE_URL", "https://integrate.api.nvidia.com/v1"
)

# ---------------------------------------------------------------------------
# TTS (Text-to-Speech) - NVIDIA Magpie TTS Multilingual 357M
# ---------------------------------------------------------------------------
MAGPIE_API_KEY = os.getenv("MAGPIE_API_KEY", "")
MAGPIE_TTS_URL = os.getenv("MAGPIE_TTS_URL", "")
MAGPIE_MODEL = os.getenv(
    "MAGPIE_MODEL", "nvidia/magpie-tts-multilingual-357m"
)

# ---------------------------------------------------------------------------
# Audio / upload limits
# ---------------------------------------------------------------------------
MAX_UPLOAD_SIZE_MB = int(os.getenv("MAX_UPLOAD_SIZE_MB", "10"))
MAX_UPLOAD_SIZE_BYTES = MAX_UPLOAD_SIZE_MB * 1024 * 1024

ALLOWED_AUDIO_CONTENT_TYPES = {
    "audio/wav",
    "audio/x-wav",
    "audio/wave",
    "audio/vnd.wave",
}

DEFAULT_SAMPLE_RATE = int(os.getenv("DEFAULT_SAMPLE_RATE", "16000"))
DEFAULT_AUDIO_FORMAT = os.getenv("DEFAULT_AUDIO_FORMAT", "wav")

# ---------------------------------------------------------------------------
# CORS
# ---------------------------------------------------------------------------
ALLOWED_ORIGINS = os.getenv("ALLOWED_ORIGINS", "*")

# ---------------------------------------------------------------------------
# Personality
# ---------------------------------------------------------------------------
PERSONALITY_FILE = os.getenv("PERSONALITY_FILE", "config/robot_personality.txt")


def get_provider_status() -> dict:
    """
    Return whether each provider is configured.

    Mock providers are always considered configured because they need no
    external credentials. Real providers are configured only when their API
    key (or endpoint) is present.
    """
    return {
        "stt": {
            "provider": STT_PROVIDER,
            "configured": STT_PROVIDER == "mock" or bool(HUGGINGFACE_API_KEY),
        },
        "llm": {
            "provider": LLM_PROVIDER,
            "configured": LLM_PROVIDER == "mock" or bool(NVIDIA_NIM_API_KEY),
        },
        "tts": {
            "provider": TTS_PROVIDER,
            "configured": TTS_PROVIDER == "mock"
            or bool(MAGPIE_API_KEY or MAGPIE_TTS_URL),
        },
    }


def get_upload_limit() -> int:
    """Return the maximum allowed upload size in bytes."""
    return MAX_UPLOAD_SIZE_BYTES


def get_personality() -> str:
    """
    Load the robot personality system prompt from the personality file.

    Returns the file contents, or a default prompt if the file is missing.
    """
    import os

    default = (
        "You are a friendly, intelligent, curious, and helpful AI companion "
        "robot. Keep responses concise and suitable for text-to-speech."
    )
    try:
        with open(PERSONALITY_FILE, "r", encoding="utf-8") as f:
            content = f.read().strip()
        if content:
            return content
    except (FileNotFoundError, OSError):
        pass
    return default
