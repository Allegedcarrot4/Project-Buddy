"""
Audio utility functions.

Handles WAV validation and minimal audio generation for mock TTS.
Designed to be easy to extend with compression or chunked streaming later.
"""

import io
import wave
from typing import Dict, Any

from app.utils.errors import ValidationError


def validate_wav(audio_data: bytes, max_size: int) -> Dict[str, Any]:
    """
    Validate an uploaded WAV file.

    Returns a dict with audio properties (channels, sample width, frame rate)
    if valid. Raises ValidationError otherwise.
    """
    if not audio_data:
        raise ValidationError("No audio data received")

    if len(audio_data) < 100:
        raise ValidationError("Audio data is too small to be a valid recording")

    if len(audio_data) > max_size:
        raise ValidationError(
            f"Audio file too large: {len(audio_data)} bytes (max {max_size})"
        )

    try:
        with wave.open(io.BytesIO(audio_data), "rb") as wf:
            info = {
                "channels": wf.getnchannels(),
                "sample_width": wf.getsampwidth(),
                "frame_rate": wf.getframerate(),
                "frames": wf.getnframes(),
            }
    except wave.Error as exc:
        raise ValidationError(f"Invalid WAV file: {exc}")

    return info


def make_silent_wav(sample_rate: int = 16000, duration_ms: int = 500) -> bytes:
    """Create a small silent WAV file in memory (useful for mocks/tests)."""
    num_samples = int(sample_rate * duration_ms / 1000)
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        wf.writeframes(b"\x00\x00" * num_samples)
    return buffer.getvalue()
