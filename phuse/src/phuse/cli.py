"""phuse CLI: index, query, status, setup."""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

EXIT_OK = 0
EXIT_NO_HITS = 1
EXIT_ERROR = 2


def default_db_path(repo: Path) -> Path:
    key = hashlib.sha1(str(repo.resolve()).encode()).hexdigest()[:16]
    return Path.home() / ".cache" / "phuse" / "indexes" / f"{key}.db"


def _open_store(args):
    from .store import Store

    repo = Path(args.repo).resolve()
    db = Path(args.db) if getattr(args, "db", None) else default_db_path(repo)
    return Store(db), repo


def _load_embedder(strict: bool):
    from . import embedder

    if strict and not embedder.model_present():
        print("error: model not downloaded; run `phuse setup` first", file=sys.stderr)
        sys.exit(EXIT_ERROR)
    emb = embedder.load_embedder()
    if isinstance(emb, embedder.HashEmbedder):
        print("warning: semantic model not found, using non-semantic hash embedder"
              " (run `phuse setup`)", file=sys.stderr)
    return emb


def cmd_index(args) -> int:
    from .indexer import index_repo

    store, repo = _open_store(args)
    try:
        emb = _load_embedder(args.strict)
        if args.full:
            store.conn.execute("DELETE FROM files")
            store.conn.commit()

        def progress(path, n_chunks):
            if not args.json:
                print(f"indexed {path} ({n_chunks} chunks)", file=sys.stderr)

        stats = index_repo(repo, store, emb, full=args.full, progress=progress)
        if args.json:
            print(json.dumps(stats, indent=2))
        else:
            print(f"changed={stats['changed']} files={stats['total_files']}"
                  f" chunks={stats['chunks']} edges={stats['edges']}")
        return EXIT_OK
    finally:
        store.close()


def cmd_query(args) -> int:
    from .query import search

    store, _ = _open_store(args)
    try:
        emb = _load_embedder(args.strict)
        results, corrections = search(store, emb, args.query, k=args.k,
                                      expand=not args.no_expand, correct=not args.no_correct,
                                      kind=args.kind)
        if args.json:
            print(json.dumps({"count": len(results), "corrections": corrections, "results": results}, indent=2))
        else:
            for original, fixed in corrections.items():
                print(f"note: corrected '{original}' -> '{fixed}'")
            for r in results:
                via = f"  via {r['via']}" if r.get("via") else ""
                print(f"{r['path']}:{r['line_start']}: {r['symbol']}"
                      f" [{r['kind']}] score={r['score']}{via}")
        return EXIT_OK if results else EXIT_NO_HITS
    finally:
        store.close()


def cmd_sym(args) -> int:
    store, _ = _open_store(args)
    try:
        chunks = store.chunks_for_symbol(args.symbol, limit=10)
        if not chunks:
            rows = store.conn.execute(
                "SELECT id FROM chunks WHERE symbol LIKE ? LIMIT 10", (f"%{args.symbol}%",)
            ).fetchall()
            chunks = [store.get_chunk(r[0]) for r in rows]
            chunks = [c for c in chunks if c]
        if args.json:
            for c in chunks:
                c["snippet"] = c.pop("text", "")[:400]
            print(json.dumps({"count": len(chunks), "results": chunks}, indent=2))
        else:
            for c in chunks:
                print(f"{c['path']}:{c['line_start']}: {c['symbol']} [{c['kind']}]")
        return EXIT_OK if chunks else EXIT_NO_HITS
    finally:
        store.close()


def cmd_status(args) -> int:
    store, repo = _open_store(args)
    try:
        stats = store.counts()
        stats["db"] = str(store.db_path)
        stats["repo"] = str(repo)
        if args.json:
            print(json.dumps(stats, indent=2))
        else:
            print(f"db={stats['db']} files={stats['files']} chunks={stats['chunks']}"
                  f" edges={stats['edges']}")
        return EXIT_OK
    finally:
        store.close()


def cmd_setup(args) -> int:
    from . import embedder

    d = embedder.download_model()
    print(f"model ready in {d}")
    return EXIT_OK


def cmd_graph(args) -> int:
    from .graph import export_graphml

    store, _ = _open_store(args)
    try:
        rels = [r.strip() for r in args.rel.split(",") if r.strip()] if args.rel else None
        stats = export_graphml(store, Path(args.out), kind=args.kind, rels=rels)
        if args.json:
            print(json.dumps(stats, indent=2))
        else:
            print(f"wrote {stats['out']} nodes={stats['nodes']} edges={stats['edges']}"
                  f" externals={stats['externals']}")
        return EXIT_OK
    finally:
        store.close()


def build_parser() -> argparse.ArgumentParser:
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--repo", default=".", help="repository root (default: cwd)")
    common.add_argument("--db", default=None, help="override index database path")
    common.add_argument("--json", action="store_true", help="machine-readable output")
    common.add_argument("--strict", action="store_true", help="fail instead of degrading to hash embedder")
    p = argparse.ArgumentParser(prog="phuse", description="Local-only semantic code search", parents=[common])
    sub = p.add_subparsers(dest="command", required=True)

    p_index = sub.add_parser("index", help="incrementally index the repository", parents=[common])
    p_index.add_argument("--full", action="store_true", help="re-index all files")
    p_index.set_defaults(func=cmd_index)

    p_q = sub.add_parser("q", help="hybrid semantic + full-text search", parents=[common])
    p_q.add_argument("query")
    p_q.add_argument("-k", type=int, default=10)
    p_q.add_argument("--no-expand", action="store_true", help="disable graph expansion")
    p_q.add_argument("--no-correct", action="store_true", help="disable query correction")
    p_q.add_argument("--kind", choices=["code", "spec", "all"], default="all",
                     help="restrict results to code or spec/doc chunks")
    p_q.set_defaults(func=cmd_query)

    p_sym = sub.add_parser("sym", help="exact/fuzzy symbol lookup", parents=[common])
    p_sym.add_argument("symbol")
    p_sym.set_defaults(func=cmd_sym)

    p_st = sub.add_parser("status", help="show index statistics", parents=[common])
    p_st.set_defaults(func=cmd_status)

    p_setup = sub.add_parser("setup", help="download the local embedding model (only network use)", parents=[common])
    p_setup.set_defaults(func=cmd_setup)

    p_graph = sub.add_parser("graph", help="export the graph as GraphML (Gephi, yEd, Cytoscape, ...)", parents=[common])
    p_graph.add_argument("--out", default="phuse.graphml", help="output path (default: phuse.graphml)")
    p_graph.add_argument("--kind", choices=["code", "spec", "all"], default="all",
                         help="restrict exported nodes (default: all)")
    p_graph.add_argument("--rel", default=None, help="comma-separated relation filter, e.g. inherits,calls")
    p_graph.set_defaults(func=cmd_graph)
    return p


def main(argv=None) -> int:
    args = build_parser().parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
