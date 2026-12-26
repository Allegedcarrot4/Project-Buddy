"""
Health check endpoint.

Returns backend status, version, and whether each model provider is
configured. No secrets or sensitive environment values are exposed.
"""

from fastapi import APIRouter

from app.config import API_VERSION, get_provider_status

router = APIRouter()


@router.get("/health")
async def health():
    """
    Return backend health information.

    Response includes:
    - status: always "healthy" when the server is up
    - version: backend version string
    - providers: configuration status for STT, LLM, and TTS providers
    """
    return {
        "status": "healthy",
        "version": API_VERSION,
        "providers": get_provider_status(),
    }
