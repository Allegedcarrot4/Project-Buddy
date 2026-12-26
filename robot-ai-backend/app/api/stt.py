"""
STT route.

POST /stt - accepts an audio file upload and returns recognized text.
"""

import base64

from fastapi import APIRouter, File, UploadFile, HTTPException, Query

from app.config import get_upload_limit
from app.providers.factory import create_stt_provider
from app.services.stt_service import STTService
from app.utils.audio import validate_wav
from app.utils.errors import ValidationError, STTError
from app.api.schemas import STTResponse

router = APIRouter()

# Create the STT service once at import time
_stt_service = STTService(create_stt_provider())


@router.post("/stt", response_model=STTResponse)
async def stt(
    audio: UploadFile = File(..., description="WAV audio file from the robot"),
    sample_rate: int = Query(
        default=16000, description="Expected sample rate of the audio"
    ),
):
    """
    Convert uploaded audio to text using the configured STT provider.

    - Accepts WAV audio initially
    - Validates file size and format
    - Returns recognized text
    """
    # Read the uploaded file
    audio_data = await audio.read()

    # Validate size
    try:
        validate_wav(audio_data, max_size=get_upload_limit())
    except ValidationError as exc:
        raise HTTPException(status_code=400, detail=str(exc))

    # Transcribe
    try:
        result = await _stt_service.transcribe(
            audio_data, sample_rate=sample_rate
        )
    except STTError as exc:
        raise HTTPException(status_code=502, detail=str(exc))

    return STTResponse(
        text=result.text,
        provider=result.provider,
        is_mock=result.is_mock,
    )
