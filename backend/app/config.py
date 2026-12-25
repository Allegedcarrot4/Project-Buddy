"""
Backend configuration module.
Loads environment variables and provides configuration constants.
"""

import os
from dotenv import load_dotenv

load_dotenv()

# NVIDIA NIM (Nemotron LLM)
NVIDIA_NIM_API_KEY = os.getenv("NVIDIA_NIM_API_KEY", "")
NVIDIA_NIM_MODEL = "nvidia/nemotron-3.5-super-vl-120b-a12b"
NVIDIA_NIM_BASE_URL = "https://integrate.api.nvidia.com/v1"

# Hugging Face (Parakeet STT)
HUGGINGFACE_API_KEY = os.getenv("HUGGINGFACE_API_KEY", "")
HUGGINGFACE_PARAKEET_MODEL = "nvidia/parakeet-tdt-0.6b-v3"

# Kokoro TTS
KOKORO_TTS_URL = os.getenv("KOKORO_TTS_URL", "http://localhost:8001/tts")

# Server
BACKEND_HOST = os.getenv("BACKEND_HOST", "0.0.0.0")
BACKEND_PORT = int(os.getenv("BACKEND_PORT", "8000"))
