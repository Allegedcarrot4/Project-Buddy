# ESP32 Integration Guide

Example HTTP requests the ESP32-S3 firmware can use to talk to the backend.

## Base URL

Replace `http://localhost:8000` with your deployed backend URL (e.g. your Hugging Face Space URL).

## 1. Speech-to-Text — POST /stt

The ESP32 records audio from the INMP441 microphone into a WAV buffer, then
uploads it as `multipart/form-data`.

```
POST /stt
Content-Type: multipart/form-data; boundary=----ESP32Boundary

------ESP32Boundary
Content-Disposition: form-data; name="audio"; filename="recording.wav"
Content-Type: audio/wav

<WAV bytes here>
------ESP32Boundary--
```

Example response:

```json
{
  "text": "Hello, how are you?",
  "provider": "mock",
  "is_mock": true
}
```

## 2. Chat — POST /chat

Send a text message and get an AI reply. Uses `session_id` to maintain
conversational context.

```
POST /chat
Content-Type: application/json

{
  "session_id": "robot-001",
  "message": "Hello, how are you?",
  "clear_history": false
}
```

Example response:

```json
{
  "session_id": "robot-001",
  "reply": "I'm doing well. What would you like to talk about?",
  "provider": "mock",
  "is_mock": true
}
```

- Set `"clear_history": true` to reset the conversation for that session.
- Use a unique `session_id` per robot (e.g. its MAC address or serial number).

## 3. Text-to-Speech — POST /tts

Send text and get playable audio back.

```
POST /tts
Content-Type: application/json

{
  "text": "Hello there.",
  "voice": "Magpie-Multilingual.EN-US.Aria",
  "language": "en-US"
}
```

Example response:

```json
{
  "audio": "<base64-encoded WAV audio>",
  "format": "wav",
  "sample_rate": 16000,
  "provider": "mock",
  "is_mock": true
}
```

The ESP32 decodes the base64 `audio` field into WAV bytes and plays them
through the MAX98357A amplifier and speaker.

## 4. Full Conversation — POST /conversation

The main endpoint the robot uses once the full system is operational.
Audio in, audio out.

```
POST /conversation
Content-Type: multipart/form-data; boundary=----ESP32Boundary

------ESP32Boundary
Content-Disposition: form-data; name="audio"; filename="recording.wav"
Content-Type: audio/wav

<WAV bytes here>
------ESP32Boundary
Content-Disposition: form-data; name="session_id"

robot-001
------ESP32Boundary
Content-Disposition: form-data; name="voice"

Magpie-Multilingual.EN-US.Aria
------ESP32Boundary
Content-Disposition: form-data; name="language"

en-US
------ESP32Boundary--
```

Example response:

```json
{
  "session_id": "robot-001",
  "recognized_text": "Hello, how are you?",
  "reply": "I'm doing well. What would you like to talk about?",
  "audio": "<base64-encoded WAV audio>",
  "audio_format": "wav",
  "sample_rate": 16000,
  "stt_provider": "mock",
  "llm_provider": "mock",
  "tts_provider": "mock",
  "stt_is_mock": true,
  "llm_is_mock": true,
  "tts_is_mock": true
}
```

## Audio format notes for the ESP32-S3

- **Input (robot → backend):** WAV, 16kHz, mono, 16-bit PCM. This matches what
  the INMP441 I2S microphone naturally produces.
- **Output (backend → robot):** WAV, base64-encoded in JSON. Default 16kHz,
  mono, 16-bit PCM. Small and easy to decode on the ESP32.
- The backend keeps responses compact (~500ms of silence in mock mode). Real
  TTS audio length depends on the response text.

## Example ESP32 Arduino pseudo-code

```cpp
#include <WiFi.h>
#include <HTTPClient.h>
#include <base64.h>

const char* BACKEND_URL = "http://your-backend.hf.space";

// Upload WAV audio and get back recognized text + AI reply + TTS audio
void converse(const uint8_t* wavData, size_t wavSize, const char* sessionId) {
  HTTPClient http;
  http.begin(String(BACKEND_URL) + "/conversation");
  
  // Build multipart form body
  String boundary = "----ESP32Boundary";
  String body = "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"audio\"; filename=\"recording.wav\"\r\n";
  body += "Content-Type: audio/wav\r\n\r\n";
  body += String((char*)wavData, wavSize) + "\r\n";
  body += "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"session_id\"\r\n\r\n";
  body += sessionId + "\r\n";
  body += "--" + boundary + "--\r\n";
  
  http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);
  int httpCode = http.POST(body);
  
  if (httpCode == 200) {
    String response = http.getString();
    // Parse JSON: extract recognized_text, reply, and base64 audio
    // Decode base64 audio -> WAV bytes -> play via MAX98357A I2S
  }
  
  http.end();
}
```

## CORS

The backend allows configurable CORS via the `ALLOWED_ORIGINS` environment
variable. For ESP32 direct access, set `ALLOWED_ORIGINS=*` during development,
or restrict it to your Space's domain in production.

## Rate limiting / abuse prevention

The backend has a configurable upload size limit (`MAX_UPLOAD_SIZE_MB`, default
10 MB). Keep recordings short (a few seconds) to stay well under this limit and
to upload quickly over Wi-Fi.
