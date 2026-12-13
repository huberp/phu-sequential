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
    sym_to_id: dict[str, int] = {}
    exported = 0
    for cid, symbol, ckind, path, line_start in rows:
        if not _kind_match(ckind, kind):
            continue
        node = ET.SubElement(graph, "node", {"id": str(cid)})
        for key_id, value in (("n_label", symbol), ("n_kind", ckind),
                              ("n_path", path), ("n_line", str(line_start))):
            data = ET.SubElement(node, "data", {"key": key_id})
            data.text = value
        sym_to_id.setdefault(symbol, cid)
        exported += 1

    edge_count = 0
    erows = store.conn.execute(
        "SELECT src, dst, rel FROM edges ORDER BY src, dst, rel"
    ).fetchall()
    for src, dst, rel in erows:
        if rels is not None and rel not in rels:
            continue
        sid = sym_to_id.get(src)
        did = sym_to_id.get(dst)
        if sid is None or did is None:
            continue
        edge = ET.SubElement(graph, "edge", {"source": str(sid), "target": str(did)})
        data = ET.SubElement(edge, "data", {"key": "e_rel"})
        data.text = rel
        edge_count += 1

    Path(out_path).parent.mkdir(parents=True, exist_ok=True)
    ET.ElementTree(root).write(str(out_path), encoding="utf-8", xml_declaration=True)
    return {"nodes": exported, "edges": edge_count, "out": str(out_path)}
