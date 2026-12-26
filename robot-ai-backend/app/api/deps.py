"""
Shared service instances.

All API route modules import their services from here so that chat and
/conversation share the same session manager (and therefore the same
conversation history) and the same provider-backed services.
"""

from app.config import get_personality
from app.providers.factory import (
    create_stt_provider,
    create_llm_provider,
    create_tts_provider,
)
from app.services.stt_service import STTService
from app.services.llm_service import LLMService
from app.services.tts_service import TTSService
from app.services.conversation_service import ConversationService
from app.sessions.session_manager import SessionManager

# Shared session manager: chat and /conversation both use this one
session_manager = SessionManager()

# Provider-backed services
stt_service = STTService(create_stt_provider())
llm_service = LLMService(create_llm_provider())
tts_service = TTSService(create_tts_provider())

# Conversation service orchestrates STT -> LLM -> TTS with session context
conversation_service = ConversationService(
    stt_service=stt_service,
    llm_service=llm_service,
    tts_service=tts_service,
    session_manager=session_manager,
    system_prompt=get_personality(),
)

__all__ = [
    "session_manager",
    "stt_service",
    "llm_service",
    "tts_service",
    "conversation_service",
]
