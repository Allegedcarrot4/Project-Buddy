"""
Main FastAPI application entry point.
Orchestrates the STT -> LLM -> TTS pipeline for the companion robot.
"""

from fastapi import FastAPI, File, UploadFile, HTTPException
from fastapi.responses import JSONResponse
import uvicorn

from app.config import BACKEND_HOST, BACKEND_PORT
from app.stt_service import STTService
from app.llm_service import LLMService
from app.tts_service import TTSService
from app.audio_processing import AudioProcessor

app = FastAPI(title="Pocket AI Companion Backend", version="0.1.0")

# Initialize services
stt_service = STTService()
llm_service = LLMService()
tts_service = TTSService()
audio_processor = AudioProcessor()


@app.get("/")
async def root():
    return {"status": "ok", "message": "Pocket AI Companion Backend"}


@app.get("/health")
async def health():
    return {"status": "healthy"}


@app.post("/converse")
async def converse(audio: UploadFile = File(...)):
    """
    Main conversation endpoint.
    1. Receives audio from ESP32
    2. Transcribes via Parakeet STT
    3. Sends text to Nemotron LLM
    4. Generates TTS audio via Kokoro
    5. Returns response text and audio URL
    """
    try:
        # Read uploaded audio
        audio_data = await audio.read()

        # Step 1: Speech-to-text
        transcription = await stt_service.transcribe(audio_data)
        if not transcription:
            raise HTTPException(status_code=400, detail="Transcription failed or empty")

        # Step 2: Language model response
        response_text = await llm_service.generate_response(transcription)
        if not response_text:
            raise HTTPException(status_code=502, detail="LLM response failed")

        # Step 3: Text-to-speech
        audio_url = await tts_service.synthesize(response_text)

        return JSONResponse({
            "transcription": transcription,
            "response": response_text,
            "audio_url": audio_url
        })

    except HTTPException:
        raise
    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


if __name__ == "__main__":
    uvicorn.run(app, host=BACKEND_HOST, port=BACKEND_PORT)
