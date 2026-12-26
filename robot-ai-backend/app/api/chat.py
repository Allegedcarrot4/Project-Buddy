"""
Chat route.

POST /chat - accepts a text message and returns an AI response,
maintaining conversational context via session ID.
"""

from fastapi import APIRouter, HTTPException

from app.api.deps import conversation_service
from app.utils.errors import LLMError
from app.api.schemas import ChatRequest, ChatResponse

router = APIRouter()


@router.post("/chat", response_model=ChatResponse)
async def chat(request: ChatRequest):
    """
    Send a text message to the LLM and get a conversational reply.

    - Uses a configurable robot personality system prompt
    - Maintains conversational context using session_id
    - Allows conversation history to be cleared with clear_history
    """
    try:
        result = await conversation_service.handle_chat(
            session_id=request.session_id,
            message=request.message,
            clear_history=request.clear_history,
        )
    except LLMError as exc:
        raise HTTPException(status_code=502, detail=str(exc))

    return ChatResponse(
        session_id=result["session_id"],
        reply=result["reply"],
        provider=result["provider"],
        is_mock=result["is_mock"],
    )
