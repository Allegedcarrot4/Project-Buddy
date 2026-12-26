"""
Custom exceptions for the backend.

Used by services and providers to signal errors that should be turned
into clear, client-facing HTTP responses. Never includes secrets.
"""


class ProviderError(Exception):
    """Base class for provider-related errors."""


class STTError(ProviderError):
    """Raised when speech-to-text fails."""


class LLMError(ProviderError):
    """Raised when language model generation fails."""


class TTSError(ProviderError):
    """Raised when text-to-speech fails."""


class ValidationError(ProviderError):
    """Raised when input validation fails."""


class ConfigurationError(ProviderError):
    """Raised when the backend is misconfigured (e.g. missing API key)."""
