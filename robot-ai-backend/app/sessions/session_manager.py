"""
Session management for conversational context.

Sessions are kept in memory only. Each session stores an ordered list of
messages (role/content pairs) that the LLM provider can use as context.

Limitations (documented):
- In-memory only: sessions are lost when the backend restarts.
- No persistence: not suitable for long-term memory across deployments.
- No automatic expiry: sessions grow until cleared or the server restarts.

For production, replace this with a database or Redis-backed store.
"""

from dataclasses import dataclass, field
from typing import Dict, List, Optional


@dataclass
class Message:
    """A single message in a conversation."""
    role: str  # "system", "user", or "assistant"
    content: str


@dataclass
class Session:
    """A conversation session identified by session_id."""
    session_id: str
    messages: List[Message] = field(default_factory=list)


class SessionManager:
    """Manages in-memory conversation sessions."""

    def __init__(self):
        self._sessions: Dict[str, Session] = {}

    def get_or_create(self, session_id: str) -> Session:
        """Return an existing session or create a new one."""
        if session_id not in self._sessions:
            self._sessions[session_id] = Session(session_id=session_id)
        return self._sessions[session_id]

    def get_session(self, session_id: str) -> Optional[Session]:
        """Return an existing session, or None if it does not exist."""
        return self._sessions.get(session_id)

    def add_message(self, session_id: str, role: str, content: str) -> None:
        """Append a message to a session's history."""
        session = self.get_or_create(session_id)
        session.messages.append(Message(role=role, content=content))

    def get_history(self, session_id: str) -> List[Message]:
        """Return the message history for a session."""
        session = self.get_or_create(session_id)
        return list(session.messages)

    def clear_session(self, session_id: str) -> bool:
        """Remove all messages from a session (keeps the session itself)."""
        if session_id in self._sessions:
            self._sessions[session_id].messages = []
            return True
        return False

    def delete_session(self, session_id: str) -> bool:
        """Completely remove a session."""
        if session_id in self._sessions:
            del self._sessions[session_id]
            return True
        return False

    def list_sessions(self) -> List[str]:
        """Return all active session IDs."""
        return list(self._sessions.keys())
