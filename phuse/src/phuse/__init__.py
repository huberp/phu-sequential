"""phuse: local-only semantic code search (prototype)."""

from .chunker import Chunk, chunk_source
from .store import Store
from .indexer import index_repo
from .query import search

__all__ = ["Chunk", "chunk_source", "Store", "index_repo", "search"]
__version__ = "0.1.0"
