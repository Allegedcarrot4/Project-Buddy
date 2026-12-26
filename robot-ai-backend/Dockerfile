# Dockerfile for Pocket AI Companion Backend
# Hugging Face Spaces-compatible Docker Space

FROM python:3.11-slim

WORKDIR /app

# Install system dependencies
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    && rm -rf /var/lib/apt/lists/*

# Copy and install Python dependencies
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

# Copy application code
COPY app ./app
COPY config ./config

# Expose the port Hugging Face Spaces expects
ENV PORT=7860
EXPOSE 7860

# Hugging Face Spaces requires binding to 0.0.0.0 on the PORT env var
ENV BACKEND_HOST=0.0.0.0
ENV BACKEND_PORT=7860

# Default providers run in mock mode. Set real provider keys via HF Space Secrets:
#   STT_PROVIDER=hf
#   LLM_PROVIDER=nvidia-nim
#   TTS_PROVIDER=magpie
#   HUGGINGFACE_API_KEY=...
#   NVIDIA_NIM_API_KEY=...
#   MAGPIE_API_KEY=...
CMD ["python", "-m", "app.main"]
