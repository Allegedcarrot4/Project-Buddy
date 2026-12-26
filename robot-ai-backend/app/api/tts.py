"""
TTS route.

POST /tts - accepts text and voice settings, returns generated audio.
"""

import base64

from fastapi import APIRouter, HTTPException

from app.providers.factory import create_tts_provider
from app.services.tts_service import TTSService
from app.utils.errors import TTSError
from app.api.schemas import TTSRequest, TTSResponse

router = APIRouter()

_tts_service = TTSService(create_tts_provider())


@router.post("/tts", response_model=TTSResponse)
async def tts(request: TTSRequest):
    """
    Convert text to speech using the configured TTS provider.

    - Allows voice and language selection where supported
    - Returns base64-encoded audio with format and sample rate
    """
    try:
        result = await _tts_service.synthesize(
            request.text, voice=request.voice, language=request.language
        )
    except TTSError as exc:
        raise HTTPException(status_code=502, detail=str(exc))

    return TTSResponse(
        audio=base64.b64encode(result.audio).decode("ascii"),
        format=result.format,
        sample_rate=result.sample_rate,
        provider=result.provider,
        is_mock=result.is_mock,
    )
