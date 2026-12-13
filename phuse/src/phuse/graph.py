"""GraphML export of the stored graph (REQ-PHUSE-40 to REQ-PHUSE-42)."""

from __future__ import annotations

import xml.etree.ElementTree as ET
from pathlib import Path

from .query import _kind_match
from .store import Store

NS = "http://graphml.graphdrawing.org/xmlns"
NODE_KEYS = [("n_label", "label", "string"), ("n_kind", "kind", "string"),
             ("n_path", "path", "string"), ("n_line", "line_start", "int")]
EDGE_KEYS = [("e_rel", "rel", "string")]


def export_graphml(store: Store, out_path: Path, kind: str = "all",
                   rels: list[str] | None = None) -> dict:
    root = ET.Element("graphml", {"xmlns": NS})
    for key_id, name, attr_type in NODE_KEYS + EDGE_KEYS:
        ET.SubElement(root, "key", {
            "id": key_id, "for": "node" if key_id.startswith("n_") else "edge",
            "attr.name": name, "attr.type": attr_type,
        })
    graph = ET.SubElement(root, "graph", {"edgedefault": "directed"})

    rows = store.conn.execute(
        "SELECT id, symbol, kind, path, line_start FROM chunks ORDER BY id"
    ).fetchall()
    sym_info: dict[str, tuple[int, str]] = {}
    for cid, symbol, ckind, path, line_start in rows:
        sym_info.setdefault(symbol, (cid, ckind))

    exported = 0
    for cid, symbol, ckind, path, line_start in rows:
        if not _kind_match(ckind, kind):
            continue
        node = ET.SubElement(graph, "node", {"id": str(cid)})
        for key_id, value in (("n_label", symbol), ("n_kind", ckind),
                              ("n_path", path), ("n_line", str(line_start))):
            data = ET.SubElement(node, "data", {"key": key_id})
            data.text = value
        exported += 1

    external: dict[str, ET.Element] = {}

    def resolve(sym: str) -> tuple[str, str] | None:
        info = sym_info.get(sym)
        if info is None:
            return ("external", sym) if kind == "all" else None
        cid, ckind = info
        if not _kind_match(ckind, kind):
            return None
        return ("chunk", str(cid))

    edge_rows = []
    erows = store.conn.execute(
        "SELECT src, dst, rel FROM edges ORDER BY src, dst, rel"
    ).fetchall()
    for src, dst, rel in erows:
        if rels is not None and rel not in rels:
            continue
        sres = resolve(src)
        dres = resolve(dst)
        if sres is None or dres is None:
            continue
        if rel == "calls" and (sres[0] == "external" or dres[0] == "external"):
            continue
        edge_rows.append((sres, dres, rel))

    for kind_tag, sym in {t for res in edge_rows for t in res if t[0] == "external"}:
        ext_id = f"ext::{sym}"
        node = ET.SubElement(graph, "node", {"id": ext_id})
        for key_id, value in (("n_label", sym), ("n_kind", "external"),
                              ("n_path", ""), ("n_line", "0")):
            data = ET.SubElement(node, "data", {"key": key_id})
            data.text = value
        external[ext_id] = node

    edge_count = 0
    for sres, dres, rel in edge_rows:
        sid = sres[1] if sres[0] == "chunk" else f"ext::{sres[1]}"
        did = dres[1] if dres[0] == "chunk" else f"ext::{dres[1]}"
        if sid == did:
            continue
        edge = ET.SubElement(graph, "edge", {"source": sid, "target": did})
        data = ET.SubElement(edge, "data", {"key": "e_rel"})
        data.text = rel
        edge_count += 1

    Path(out_path).parent.mkdir(parents=True, exist_ok=True)
    ET.ElementTree(root).write(str(out_path), encoding="utf-8", xml_declaration=True)
    return {"nodes": exported + len(external), "edges": edge_count,
            "externals": len(external), "out": str(out_path)}
