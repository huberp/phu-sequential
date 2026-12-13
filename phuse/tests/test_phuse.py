from pathlib import Path

import pytest

from phuse.chunker import chunk_source
from phuse.embedder import HashEmbedder
from phuse.indexer import index_repo
from phuse.query import search
from phuse.store import Store

CPP = b"""
namespace phu {

/// Stores chunks in SQLite.
class ChunkStore {
public:
    void put(const Chunk& c);
};

/** Semantic index over a codebase. */
class SemanticIndex : public ChunkStore {
public:
    void insert(const std::string& path) {
        ChunkStore store;
        store.put(Chunk{});
    }
};

enum class Mode { Fast, Exact };

#define PHU_MAX 64

class Rendezvous {
public:
    void arm(bool ready);
    bool resumeAtBlockStart();
};

class LaneEngine : public SemanticIndex {
public:
    void onBlock() {
        rendezvous_.arm(true);
        if (rendezvous_.resumeAtBlockStart()) {
            reset();
        }
    }
private:
    Rendezvous rendezvous_;
};

}
"""


@pytest.fixture()
def repo(tmp_path: Path) -> Path:
    src = tmp_path / "src"
    src.mkdir()
    (src / "index.cpp").write_bytes(CPP)
    (tmp_path / ".gitignore").write_text("build/\n")
    (tmp_path / "build" / "gen.cpp").parent.mkdir()
    (tmp_path / "build" / "gen.cpp").write_bytes(b"void generated() {}")
    return tmp_path


@pytest.fixture()
def store(repo: Path) -> Store:
    s = Store(tmp_db(repo))
    index_repo(repo, s, HashEmbedder(), full=True)
    return s


def tmp_db(repo: Path) -> Path:
    return repo.parent / "index.db"


def test_chunker_extracts_symbols():
    result = chunk_source("index.cpp", CPP)
    symbols = {c.symbol for c in result.chunks}
    assert "phu::ChunkStore" in symbols
    assert "phu::SemanticIndex::insert" in symbols
    kinds = {c.kind for c in result.chunks}
    assert "class" in kinds
    assert "method" in kinds


def test_chunker_attaches_doc_comments():
    result = chunk_source("index.cpp", CPP)
    by_symbol = {c.symbol: c for c in result.chunks}
    assert "Semantic index over a codebase." in by_symbol["phu::SemanticIndex"].doc_comment
    assert "Stores chunks in SQLite." in by_symbol["phu::ChunkStore"].doc_comment


def test_chunker_edges():
    result = chunk_source("index.cpp", CPP)
    rels = {(e[0], e[2]) for e in result.edges}
    assert ("phu::SemanticIndex", "inherits") in rels
    assert ("phu::SemanticIndex::insert", "calls") in rels


def test_index_skips_gitignore_and_build(repo: Path, store: Store):
    paths = {p for (p,) in store.conn.execute("SELECT path FROM files")}
    assert "src/index.cpp" in paths
    assert not any(p.startswith("build/") for p in paths)


def test_incremental_index_only_changes_changed_files(repo: Path, store: Store):
    before = store.counts()
    stats = index_repo(repo, store, HashEmbedder())
    assert stats["changed"] == 0
    assert store.counts() == before

    (repo / "src" / "index.cpp").write_bytes(CPP + b"\nvoid extra() {}\n")
    stats = index_repo(repo, store, HashEmbedder())
    assert stats["changed"] == 1


def test_hybrid_search_finds_relevant_symbol(store: Store):
    results, corrections = search(store, HashEmbedder(), "semantic index insert", k=5, expand=False)
    assert corrections == {}
    assert results
    assert any("SemanticIndex" in r["symbol"] for r in results)


def test_fts_find_macro(store: Store):
    results, _ = search(store, HashEmbedder(), "PHU_MAX", k=5, expand=False)
    assert results
    assert "PHU_MAX" in results[0]["snippet"] or any(
        "PHU_MAX" in r["snippet"] for r in results
    )


def test_query_correction_fixes_typo(store: Store):
    results, corrections = search(store, HashEmbedder(), "what is rendevouzes doing", k=5, expand=False)
    assert corrections == {"rendevouzes": "rendezvous"}
    assert any("Rendezvous" in r["symbol"] or "rendezvous" in r["snippet"] for r in results)
    assert all(r["corrections"] == corrections for r in results)


def test_no_correction_for_known_token(store: Store):
    _, corrections = search(store, HashEmbedder(), "SemanticIndex insert", k=5, expand=False)
    assert corrections == {}


def test_correction_respects_distance_limit(store: Store):
    _, corrections = search(store, HashEmbedder(), "XyzzyIndex", k=5, expand=False)
    assert corrections == {}


def test_natural_word_not_corrected(store: Store):
    _, corrections = search(store, HashEmbedder(), "what are the most important concepts", k=5, expand=False)
    assert corrections == {}


def test_correction_opt_out(store: Store):
    results, corrections = search(store, HashEmbedder(), "what is rendevouzes doing",
                                  k=5, expand=False, correct=False)
    assert corrections == {}
    assert all(r["corrections"] == {} for r in results)


def test_graph_expansion_adds_related_class(store: Store):
    results, _ = search(store, HashEmbedder(), "semantic index insert", k=3, expand=True)
    symbols = {r["symbol"] for r in results}
    via = [r["via"] for r in results if r.get("via")]
    assert "phu::ChunkStore" in symbols or any("ChunkStore" in v for v in via)


def test_sym_lookup(store: Store):
    chunks = store.chunks_for_symbol("phu::SemanticIndex::insert")
    assert len(chunks) == 1
    assert chunks[0]["path"] == "src/index.cpp"
