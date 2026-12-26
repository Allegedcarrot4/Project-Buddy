"""
Conversation route.

POST /conversation - full audio-in / audio-out cycle:
  STT -> LLM -> TTS.
"""

import base64

from fastapi import APIRouter, File, UploadFile, HTTPException, Form

from app.api.deps import conversation_service
from app.config import get_upload_limit
from app.utils.audio import validate_wav
from app.utils.errors import STTError, LLMError, TTSError, ValidationError
from app.api.schemas import ConversationResponse

router = APIRouter()


@router.post("/conversation", response_model=ConversationResponse)
async def conversation(
    audio: UploadFile = File(..., description="WAV audio file from the robot"),
    session_id: str = Form(..., description="Conversation session identifier"),
    voice: str = Form(default="Sofia", description="TTS voice name"),
    language: str = Form(default="en", description="TTS language code"),
):
    """
    Complete conversation cycle:
      1. Speech-to-text on uploaded audio
      2. LLM generates a reply (maintaining session context)
      3. Text-to-speech on the reply
    Returns recognized text, AI reply, and generated audio.
    """
    # Validate the uploaded audio file
    audio_data = await audio.read()
    try:
        validate_wav(audio_data, max_size=get_upload_limit())
    except ValidationError as exc:
        raise HTTPException(status_code=400, detail=str(exc))

    try:
        result = await conversation_service.handle_conversation(
            audio_data=audio_data,
            session_id=session_id,
            voice=voice,
            language=language,
        )
    except STTError as exc:
        raise HTTPException(status_code=502, detail=str(exc))
    except LLMError as exc:
        raise HTTPException(status_code=502, detail=str(exc))
    except TTSError as exc:
        raise HTTPException(status_code=502, detail=str(exc))

    return ConversationResponse(
        session_id=result["session_id"],
        recognized_text=result["recognized_text"],
        reply=result["reply"],
        audio=base64.b64encode(result["audio"]).decode("ascii"),
        audio_format=result["audio_format"],
        sample_rate=result["sample_rate"],
        stt_provider=result["stt_provider"],
        llm_provider=result["llm_provider"],
        tts_provider=result["tts_provider"],
        stt_is_mock=result["stt_is_mock"],
        llm_is_mock=result["llm_is_mock"],
        tts_is_mock=result["tts_is_mock"],
    )
