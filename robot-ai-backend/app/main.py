"""
Main FastAPI application entry point.

Creates the FastAPI app, registers API routes, configures CORS, and
provides the local development server entry point.
"""

from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware

from app.config import API_TITLE, API_VERSION, ALLOWED_ORIGINS, BACKEND_HOST, BACKEND_PORT
from app.api import health, stt, chat, tts, conversation

app = FastAPI(title=API_TITLE, version=API_VERSION)

# ---------------------------------------------------------------------------
# CORS
# ---------------------------------------------------------------------------
origins = [o.strip() for o in ALLOWED_ORIGINS.split(",") if o.strip()]
app.add_middleware(
    CORSMiddleware,
    allow_origins=origins if origins else ["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

# ---------------------------------------------------------------------------
# Routes
# ---------------------------------------------------------------------------
app.include_router(health.router, prefix="", tags=["health"])
app.include_router(stt.router, prefix="", tags=["stt"])
app.include_router(chat.router, prefix="", tags=["chat"])
app.include_router(tts.router, prefix="", tags=["tts"])
app.include_router(conversation.router, prefix="", tags=["conversation"])


@app.get("/")
async def root():
    """Return a simple message confirming the backend is running."""
    return {
        "status": "ok",
        "message": "Pocket AI Companion Backend is running",
        "version": API_VERSION,
    }


if __name__ == "__main__":
    import uvicorn

    uvicorn.run(app, host=BACKEND_HOST, port=BACKEND_PORT)
