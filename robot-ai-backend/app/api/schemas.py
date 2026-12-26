"""API request/response models using Pydantic."""

from typing import Optional, List, Dict, Any
from pydantic import BaseModel, Field, conint, constr


# ---------------------------------------------------------------------------
# /stt
# ---------------------------------------------------------------------------
class STTResponse(BaseModel):
    text: str = Field(..., description="Recognized speech text")
    provider: str = Field(..., description="STT provider name")
    is_mock: bool = Field(..., description="True if output is from a mock provider")


# ---------------------------------------------------------------------------
# /chat
# ---------------------------------------------------------------------------
class ChatRequest(BaseModel):
    session_id: str = Field(..., description="Conversation session identifier")
    message: str = Field(..., min_length=1, description="User message")
    clear_history: bool = Field(
        default=False, description="If true, clear conversation history before replying"
    )


class ChatResponse(BaseModel):
    session_id: str
    reply: str = Field(..., description="AI response text")
    provider: str
    is_mock: bool


# ---------------------------------------------------------------------------
# /tts
# ---------------------------------------------------------------------------
class TTSRequest(BaseModel):
    text: str = Field(..., min_length=1, description="Text to synthesize")
    voice: str = Field(default="Sofia", description="Voice name (where supported)")
    language: str = Field(default="en", description="Language code (where supported)")


class TTSResponse(BaseModel):
    audio: str = Field(..., description="Base64-encoded audio data")
    format: str = Field(..., description="Audio format (e.g. wav)")
    sample_rate: int = Field(..., description="Audio sample rate in Hz")
    provider: str
    is_mock: bool


# ---------------------------------------------------------------------------
# /conversation
# ---------------------------------------------------------------------------
class ConversationRequest(BaseModel):
    session_id: str = Field(..., description="Conversation session identifier")
    voice: str = Field(default="Sofia", description="TTS voice name")
    language: str = Field(default="en", description="TTS language code")


class ConversationResponse(BaseModel):
    session_id: str
    recognized_text: str = Field(..., description="Text recognized from audio")
    reply: str = Field(..., description="AI response text")
    audio: str = Field(..., description="Base64-encoded generated audio")
    audio_format: str = Field(..., description="Audio format")
    sample_rate: int = Field(..., description="Audio sample rate in Hz")
    stt_provider: str
    llm_provider: str
    tts_provider: str
    stt_is_mock: bool
    llm_is_mock: bool
    tts_is_mock: bool
