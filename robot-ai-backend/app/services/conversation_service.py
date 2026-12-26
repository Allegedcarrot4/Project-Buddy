"""
Conversation service.

Orchestrates the full STT -> LLM -> TTS pipeline and manages
conversational context via the session manager.
"""

from typing import List, Dict
from app.sessions.session_manager import SessionManager, Message
from app.services.stt_service import STTService
from app.services.llm_service import LLMService
from app.services.tts_service import TTSService
from app.utils.errors import STTError, LLMError, TTSError


class ConversationService:
    def __init__(
        self,
        stt_service: STTService,
        llm_service: LLMService,
        tts_service: TTSService,
        session_manager: SessionManager,
        system_prompt: str,
    ):
        self.stt_service = stt_service
        self.llm_service = llm_service
        self.tts_service = tts_service
        self.session_manager = session_manager
        self.system_prompt = system_prompt

    async def handle_stt(self, audio_data: bytes, **kwargs) -> Dict:
        """Run speech-to-text on uploaded audio."""
        result = await self.stt_service.transcribe(audio_data, **kwargs)
        return {
            "text": result.text,
            "provider": result.provider,
            "is_mock": result.is_mock,
        }

    async def handle_chat(
        self, session_id: str, message: str, clear_history: bool = False
    ) -> Dict:
        """
        Run the LLM on a user message within a conversation session.

        Maintains conversational context using the session manager.
        """
        if clear_history:
            self.session_manager.clear_session(session_id)

        # Ensure the session has a system prompt
        session = self.session_manager.get_or_create(session_id)
        if not session.messages:
            self.session_manager.add_message(
                session_id, "system", self.system_prompt
            )

        # Add user message
        self.session_manager.add_message(session_id, "user", message)

        # Build message history for the LLM
        history = self.session_manager.get_history(session_id)
        messages = [{"role": m.role, "content": m.content} for m in history]

        # Generate reply
        result = await self.llm_service.generate(messages)

        # Add assistant reply to history
        self.session_manager.add_message(session_id, "assistant", result.reply)

        return {
            "session_id": session_id,
            "reply": result.reply,
            "provider": result.provider,
            "is_mock": result.is_mock,
        }

    async def handle_tts(
        self, text: str, voice: str = "Sofia", language: str = "en", **kwargs
    ) -> Dict:
        """Run text-to-speech on a text string."""
        result = await self.tts_service.synthesize(
            text, voice=voice, language=language, **kwargs
        )
        return {
            "audio": result.audio,
            "format": result.format,
            "sample_rate": result.sample_rate,
            "provider": result.provider,
            "is_mock": result.is_mock,
        }

    async def handle_conversation(
        self,
        audio_data: bytes,
        session_id: str,
        voice: str = "Sofia",
        language: str = "en",
        stt_kwargs: Dict | None = None,
        tts_kwargs: Dict | None = None,
    ) -> Dict:
        """
        Full audio-in / audio-out conversation cycle:
          1. STT: audio -> text
          2. LLM: text -> reply text
          3. TTS: reply text -> audio
        """
        stt_kwargs = stt_kwargs or {}
        tts_kwargs = tts_kwargs or {}

        # Step 1: Speech-to-text
        stt_result = await self.stt_service.transcribe(audio_data, **stt_kwargs)
        recognized_text = stt_result.text

        # Step 2: Language model (maintain context)
        session = self.session_manager.get_or_create(session_id)
        if not session.messages:
            self.session_manager.add_message(
                session_id, "system", self.system_prompt
            )
        self.session_manager.add_message(session_id, "user", recognized_text)
        history = self.session_manager.get_history(session_id)
        messages = [{"role": m.role, "content": m.content} for m in history]
        llm_result = await self.llm_service.generate(messages)
        reply_text = llm_result.reply
        self.session_manager.add_message(session_id, "assistant", reply_text)

        # Step 3: Text-to-speech
        tts_result = await self.tts_service.synthesize(
            reply_text, voice=voice, language=language, **tts_kwargs
        )

        return {
            "session_id": session_id,
            "recognized_text": recognized_text,
            "reply": reply_text,
            "audio": tts_result.audio,
            "audio_format": tts_result.format,
            "sample_rate": tts_result.sample_rate,
            "stt_provider": stt_result.provider,
            "llm_provider": llm_result.provider,
            "tts_provider": tts_result.provider,
            "stt_is_mock": stt_result.is_mock,
            "llm_is_mock": llm_result.is_mock,
            "tts_is_mock": tts_result.is_mock,
        }
