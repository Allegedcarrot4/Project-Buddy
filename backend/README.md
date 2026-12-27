# Pocket-Sized AI Companion Robot - Backend

FastAPI service that orchestrates the STT -> LLM -> TTS pipeline for an
ESP32-S3 touchscreen companion robot.

## Project structure

```
backend/
├── app/
│   ├── main.py              # FastAPI app entry point
│   ├── config.py            # Environment variable configuration
│   ├── api/                 # REST API route modules
│   │   ├── health.py        # GET /health
│   │   ├── stt.py           # POST /stt
│   │   ├── chat.py          # POST /chat
│   │   ├── tts.py           # POST /tts
│   │   └── conversation.py  # POST /conversation
│   ├── services/            # STT, LLM, TTS, conversation services
│   ├── providers/           # Provider adapter base classes & implementations
│   ├── sessions/            # Session management
│   └── utils/               # Audio utilities, error handling
├── config/
│   └── robot_personality.txt  # Robot personality system prompt
├── tests/
├── requirements.txt
├── Dockerfile
├── .dockerignore
├── .env.example
└── README.md
```

## API endpoints

| Method | Endpoint | Description |
|--------|----------|-------------|
| GET | `/` | Backend status message |
| GET | `/health` | Health, version, provider configuration status |
| POST | `/stt` | Speech-to-text (WAV audio upload) |
| POST | `/chat` | Chat with the LLM (text in, text out, session-based) |
| POST | `/tts` | Text-to-speech (text in, audio out) |
| POST | `/conversation` | Full audio-in / audio-out cycle (STT -> LLM -> TTS) |

## Local development

1. Copy `.env.example` to `.env` and fill in any API keys you want to use.
   Leave providers as `mock` to run without external services.

2. Create a virtual environment and install dependencies:

   ```powershell
   python -m venv .venv
   .venv\Scripts\Activate.ps1
   pip install -r requirements.txt
   ```

3. Run the server:

   ```powershell
   cd backend
   python -m app.main
   ```

   Or with uvicorn directly:

   ```powershell
   uvicorn app.main:app --reload --host 0.0.0.0 --port 8000
   ```

4. Open http://localhost:8000/health to verify the backend is running.

## Deployment to Hugging Face Spaces

### Important: model hosting

The backend itself runs on Hugging Face Spaces (as a Docker Space), but the
three AI models are **hosted externally**:

| Model | Provider | Access method | Runs on HF Space? |
|-------|----------|---------------|-------------------|
| STT: Parakeet TDT 0.6B v3 | Hugging Face Inference API | `api-inference.huggingface.co` | No (external API) |
| LLM: Nemotron 3.5 Super VL 120B | NVIDIA NIM | `integrate.api.nvidia.com` | No (external API) |
| TTS: Magpie TTS Multilingual 357M | NVIDIA NIM | `invocation.api.nvcf.nvidia.com` | No (external API) |

None of these large models can run efficiently on a free CPU-based Hugging Face
Space. The backend runs on HF Spaces and calls the external inference services
over HTTPS. You need API keys for each external service you want to use.

### Step 1: Create the Space

1. Go to https://huggingface.co/spaces and click "Create new Space".
2. Select **Docker** as the Space SDK.
3. Name it (e.g. `pocket-ai-backend`), set it to Public or Private.
4. Click "Create Space".

### Step 2: Push the Dockerfile

Push this `backend/` folder (including the `Dockerfile`) to your Space's git
repository, or upload the files through the HF web UI.

HF Spaces will build the Docker image and start the server. The `Dockerfile`
binds the server to `0.0.0.0` on port `7860`, which is what HF Spaces expects.

### Step 3: Configure Secrets

Go to your Space's **Settings** → **Secrets** (or "Repository secrets") and add:

| Secret | Value | Required for |
|--------|-------|--------------|
| `HUGGINGFACE_API_KEY` | Your HF token | STT (Parakeet) |
| `NVIDIA_NIM_API_KEY` | Your NVIDIA API key | LLM (Nemotron) |
| `MAGPIE_API_KEY` | Your NVIDIA API key | TTS (Magpie) |

Get keys from:
- Hugging Face: https://huggingface.co/settings/tokens
- NVIDIA NIM: https://build.nvidia.com

### Step 4: Configure environment variables

In your Space's **Settings** → **Environment variables**, add:

| Variable | Recommended value |
|----------|-------------------|
| `STT_PROVIDER` | `hf` (or `mock` for testing) |
| `LLM_PROVIDER` | `nvidia-nim` (or `mock` for testing) |
| `TTS_PROVIDER` | `magpie` (or `mock` for testing) |
| `BACKEND_HOST` | `0.0.0.0` |
| `BACKEND_PORT` | `7860` |

### Step 5: Verify

Open your Space's URL and visit `/health`:

```
https://your-username-pocket-ai-backend.hf.space/health
```

You should see each provider's `configured` status reflect whether you set
the corresponding API key.

## Getting API keys

- **Hugging Face API key:** https://huggingface.co/settings/tokens
- **NVIDIA NIM API key:** https://build.nvidia.com (sign up, then create an API key)

## Security

- Never commit `.env` with real API keys (it's in `.gitignore`).
- Use Hugging Face Space Secrets for production credentials.
- The backend does not log API keys or store audio recordings permanently.

## For ESP32 integration

See `ESP32_INTEGRATION.md` for example HTTP requests (STT/chat/tts/conversation)
and for the face animation serial-console commands (state/expression control,
`HELP`/`STATUS`). The firmware face is a port of Bloub's Circle robot face;
see `firmware/README.md` for the full firmware source layout, memory map and
legacy state mapping.
