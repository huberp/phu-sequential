from pathlib import Path

import pytest

from phuse.chunker import chunk_source
from phuse.embedder import HashEmbedder
from phuse.indexer import index_repo
from phuse.prose import chunk_markdown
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
    (tmp_path / "spec").mkdir()
    (tmp_path / "spec" / "state.md").write_text(SPEC_MD)
    (tmp_path / "docs").mkdir()
    (tmp_path / "docs" / "guide.md").write_text(GUIDE_MD)
    (tmp_path / "README.md").write_text("# Root\n\nnot indexed\n")
    return tmp_path


SPEC_MD = """# Lane State Management

Top intro text with the REQ-4-2 anchor.

## Serialization

The serializer writes one ValueTree per lane as specified in §9.1 of the spec.
The lane tree layout matches the child that the state serializer writes per
lane, including clamping and default handling for missing or invalid fields.

### Versioning

Versioning migrates old presets. See D-14 for the decision.

## Tiny

short.
"""

GUIDE_MD = """# User Guide

Install the plugin by copying the VST3 bundle into your plugin folder.
"""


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


def test_markdown_scope(store: Store):
    paths = {p for (p,) in store.conn.execute("SELECT path FROM files")}
    assert "spec/state.md" in paths
    assert "docs/guide.md" in paths
    assert "README.md" not in paths


def test_prose_chunking():
    result = chunk_markdown("spec/state.md", SPEC_MD)
    symbols = {c.symbol for c in result.chunks}
    assert "Lane State Management" in symbols
    assert "Lane State Management :: Serialization" in symbols
    assert not any(s.endswith(":: Tiny") for s in symbols)
    ser = next(c for c in result.chunks if c.symbol == "Lane State Management :: Serialization")
    assert "Versioning" in ser.text
    assert ser.context == ["Lane State Management"]
    for chunk in result.chunks:
        assert len(chunk.context) == len(set(chunk.context)), chunk.symbol


def test_anchor_aliases(store: Store):
    for anchor in ("REQ-4-2", "§9.1", "D-14"):
        chunks = store.chunks_for_symbol(anchor)
        assert len(chunks) == 1, anchor
        assert chunks[0]["path"] == "spec/state.md", anchor


def test_contains_edges(store: Store):
    edges = store.conn.execute("SELECT src, dst FROM edges WHERE rel = 'contains'").fetchall()
    assert ("Lane State Management", "Lane State Management :: Serialization") in edges


def test_kind_filter(store: Store):
    r_code, _ = search(store, HashEmbedder(), "serialization", k=20, kind="code")
    r_spec, _ = search(store, HashEmbedder(), "serialization", k=20, kind="spec")
    r_all, _ = search(store, HashEmbedder(), "serialization", k=20, kind="all")
    assert r_code and all(r["kind"] != "section" for r in r_code)
    assert r_spec and all(r["kind"] == "section" for r in r_spec)
    assert any(r["kind"] == "section" for r in r_all)


GRAPHML_NS = "{http://graphml.graphdrawing.org/xmlns}"


def test_graphml_export(tmp_path: Path, store: Store):
    import xml.etree.ElementTree as ET

    out = tmp_path / "g.graphml"
    from phuse.graph import export_graphml
    stats = export_graphml(store, out)
    assert stats["nodes"] == store.counts()["chunks"] + stats["externals"]
    assert stats["externals"] > 0
    root = ET.parse(out).getroot()
    assert root.tag == f"{GRAPHML_NS}graphml"
    nodes = root.findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}node")
    edges = root.findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}edge")
    assert len(nodes) == stats["nodes"]
    assert len(edges) == stats["edges"]
    data = {d.get("key"): d.text for d in nodes[0].findall(f"{GRAPHML_NS}data")}
    assert set(data) == {"n_label", "n_kind", "n_path", "n_line"}
    assert {d.get("key") for e in edges for d in e.findall(f"{GRAPHML_NS}data")} == {"e_rel"}


def test_graphml_filters(tmp_path: Path, store: Store):
    import xml.etree.ElementTree as ET

    from phuse.graph import export_graphml
    spec_out = tmp_path / "spec.graphml"
    export_graphml(store, spec_out, kind="spec")
    kinds = {d.text for n in ET.parse(spec_out).getroot().findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}node")
             for d in n.findall(f"{GRAPHML_NS}data") if d.get("key") == "n_kind"}
    assert kinds == {"section"}

    rel_out = tmp_path / "rel.graphml"
    export_graphml(store, rel_out, kind="spec", rels=["contains"])
    for e in ET.parse(rel_out).getroot().findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}edge"):
        rel = next(d for d in e.findall(f"{GRAPHML_NS}data") if d.get("key") == "e_rel")
        assert rel.text == "contains"


def test_graphml_external_nodes(tmp_path: Path, store: Store):
    import xml.etree.ElementTree as ET

    from phuse.graph import export_graphml
    out = tmp_path / "ext.graphml"
    stats = export_graphml(store, out)
    assert stats["externals"] > 0
    root = ET.parse(out).getroot()
    nodes = root.findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}node")
    kinds = {}
    for n in nodes:
        d = {x.get("key"): x.text for x in n.findall(f"{GRAPHML_NS}data")}
        kinds[n.get("id")] = d["n_kind"]
    ext_ids = [nid for nid, k in kinds.items() if k == "external"]
    assert ext_ids and all(nid.startswith("ext::") for nid in ext_ids)
    labels = set()
    for e in root.findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}edge"):
        for end in (e.get("source"), e.get("target")):
            assert end in kinds
        if e.get("source").startswith("ext::") or e.get("target").startswith("ext::"):
            rel = next(d for d in e.findall(f"{GRAPHML_NS}data") if d.get("key") == "e_rel")
            assert rel != "calls"
    for n in nodes:
        d = {x.get("key"): x.text for x in n.findall(f"{GRAPHML_NS}data")}
        if d["n_kind"] == "external":
            labels.add(d["n_label"])
    assert "put" not in labels


def test_graphml_spec_kind_has_no_externals(tmp_path: Path, store: Store):
    import xml.etree.ElementTree as ET

    from phuse.graph import export_graphml
    out = tmp_path / "spec.graphml"
    stats = export_graphml(store, out, kind="spec")
    assert stats["externals"] == 0
    kinds = {d.text for n in ET.parse(out).getroot().findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}node")
             for d in n.findall(f"{GRAPHML_NS}data") if d.get("key") == "n_kind"}
    assert "external" not in kinds


def test_edges_follow_file_changes(tmp_path: Path):
    from phuse.indexer import index_repo
    repo = tmp_path / "repo"
    (repo / "src").mkdir(parents=True)
    (repo / "src" / "index.cpp").write_bytes(CPP)
    db = Store(tmp_path / "index.db")
    index_repo(repo, db, HashEmbedder(), full=True)
    (repo / "src" / "index.cpp").write_bytes(
        CPP.replace(b"class LaneEngine : public SemanticIndex {", b"class LaneEngine {")
    )
    index_repo(repo, db, HashEmbedder())
    edges = {(src, dst, rel) for src, dst, rel in
             db.conn.execute("SELECT src, dst, rel FROM edges")}
    assert not any(src == "phu::LaneEngine" and rel == "inherits"
                   for src, dst, rel in edges)
    assert any(src == "phu::LaneEngine" and dst == "phu::Rendezvous" and rel == "has-a"
               for src, dst, rel in edges)


def test_kind_filter_drops_unresolved_endpoints(tmp_path: Path, store: Store):
    import xml.etree.ElementTree as ET

    from phuse.graph import export_graphml
    store.conn.execute(
        "INSERT INTO edges(src, dst, rel, path) VALUES ('someFreeFn', 'phu::Rendezvous', 'uses', 'x.cpp')"
    )
    store.conn.commit()
    out = tmp_path / "spec.graphml"
    stats = export_graphml(store, out, kind="spec")
    assert stats["externals"] == 0
    kinds = {d.text for n in ET.parse(out).getroot().findall(f"{GRAPHML_NS}graph/{GRAPHML_NS}node")
             for d in n.findall(f"{GRAPHML_NS}data") if d.get("key") == "n_kind"}
    assert "external" not in kinds
    full = tmp_path / "full.graphml"
    stats_full = export_graphml(store, full)
    assert stats_full["externals"] > 0


def test_qualified_out_of_line_symbols():
    from phuse.chunker import chunk_source
    src = b"""
namespace phu {

class Widget {
public:
    Widget();
    ~Widget();
    void refresh();
    bool operator==(const Widget& other) const;
    int inClass() { return 1; }
private:
    int state_;
};

class Base {};
class Derived : public Base {};

Widget::Widget() : state_(0) {}
Widget::~Widget() {}
void Widget::refresh() { state_ = 1; }
bool Widget::operator==(const Widget& other) const { return state_ == other.state_; }

}
"""
    result = chunk_source("src/widget.cpp", src)
    kinds = {c.symbol: c.kind for c in result.chunks}
    assert kinds["phu::Widget"] == "class"
    assert kinds["phu::Widget::Widget"] == "function"
    assert kinds["phu::Widget::~Widget"] == "function"
    assert kinds["phu::Widget::refresh"] == "function"
    assert kinds["phu::Widget::operator=="] == "function"
    assert kinds["phu::Widget::inClass"] == "method"
    assert kinds["phu::Derived"] == "class"
    types = {"class", "struct", "enum"}
    impls = {"function", "method", "function-part"}
    pairs = [(c.symbol, c.kind) for c in result.chunks]
    for a, ka in pairs:
        for b, kb in pairs:
            assert not (a == b and ka in types and kb in impls), \
                f"symbol collision: {a} ({ka}/{kb})"
    rels = {(e[0], e[1], e[2]) for e in result.edges}
    assert ("phu::Derived", "Base", "inherits") in rels
    assert ("phu::Widget", "Widget", "has-a") in rels
