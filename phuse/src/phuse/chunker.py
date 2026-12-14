"""Symbol-level chunking of C++ sources with tree-sitter-cpp."""

from __future__ import annotations

from dataclasses import dataclass, field

PARSER = None

LARGE_CHUNK_CHARS = 2000
SMALL_CHUNK_CHARS = 200
PART_CHARS = 1200

CLASS_TYPES = {"class_specifier", "struct_specifier"}
CONTAINER_TYPES = {
    "translation_unit",
    "namespace_definition",
    "linkage_specification",
    "declaration_list",
    "compound_statement",
}


@dataclass
class Chunk:
    path: str
    line_start: int
    line_end: int
    kind: str
    symbol: str
    context: list[str]
    signature: str
    doc_comment: str
    text: str
    embed_text: str = field(default="")
    aliases: list[str] = field(default_factory=list)


@dataclass
class FileResult:
    path: str
    chunks: list[Chunk]
    edges: list[tuple[str, str, str]]
    error: str | None = None


def _parser():
    global PARSER
    if PARSER is None:
        import tree_sitter_cpp as tscpp
        from tree_sitter import Language, Parser

        lang = Language(tscpp.language())
        try:
            PARSER = Parser(lang)
        except TypeError:
            PARSER = Parser()
            PARSER.language = lang
    return PARSER


_QUALIFIER_PARTS = {"namespace_identifier", "identifier", "field_identifier", "operator_name", "destructor_name", "template_function"}


def _func_name(declarator) -> str | None:
    if declarator is None:
        return None
    wanted = {"identifier", "field_identifier", "operator_name", "destructor_name", "template_function"}
    stack = [declarator]
    while stack:
        node = stack.pop(0)
        if node.type in wanted:
            name = _node_text(node)
            if node.type == "template_function":
                name = name.split("<")[0]
            return name
        stack.extend(node.named_children)
    return None


def _qualified_parts(node, out: list[str]):
    for child in node.named_children:
        if child.type in _QUALIFIER_PARTS:
            name = _node_text(child)
            if child.type == "template_function":
                name = name.split("<")[0]
            out.append(name)
        elif child.type == "qualified_identifier":
            _qualified_parts(child, out)


def _declarator_name_path(declarator) -> list[str]:
    node = declarator
    while node is not None:
        if node.type == "qualified_identifier":
            parts: list[str] = []
            _qualified_parts(node, parts)
            return parts
        node = node.child_by_field_name("declarator")
    if declarator is not None:
        name = _func_name(declarator)
        return [name] if name else []
    return []


def chunk_source(path: str, source: bytes) -> FileResult:
    """Parse one C/C++ source file into symbol chunks plus relationship edges."""
    fc = _FileChunker(path, source)
    try:
        tree = _parser().parse(source)
    except Exception as exc:  # noqa: BLE001 - parser init failures degrade to line windows
        return FileResult(path=path, chunks=_line_windows(path, source), edges=[], error=str(exc))
    if tree.root_node.has_error:
        fc.fallback_windows = _line_windows(path, source)
    fc._walk(tree.root_node, [])
    return fc.finish()


def _node_text(node) -> str:
    return node.text.decode("utf-8", errors="replace")


def _line_windows(path: str, source: bytes, window: int = 80) -> list[Chunk]:
    lines = source.decode("utf-8", errors="replace").splitlines()
    chunks = []
    for i in range(0, max(len(lines), 1), window):
        part = lines[i : i + window]
        if not part:
            break
        chunks.append(
            Chunk(
                path=path,
                line_start=i + 1,
                line_end=i + len(part),
                kind="window",
                symbol=f"{path}:{i + 1}",
                context=[],
                signature="",
                doc_comment="",
                text="\n".join(part),
            )
        )
    return chunks


class _FileChunker:
    def __init__(self, path: str, source: bytes):
        self.path = path
        self.src = source
        self.chunks: list[Chunk] = []
        self.edges: list[tuple[str, str, str]] = []
        self.small: list[tuple[int, int, Chunk]] = []
        self._pending_docs: list[str] = []
        self._pending_template: str | None = None
        self.fallback_windows: list[Chunk] | None = None

    def _text(self, node) -> str:
        return _node_text(node)

    def _flush_docs(self) -> str:
        docs = "\n".join(self._pending_docs)
        self._pending_docs = []
        return docs

    def _walk_children(self, node, ctx: list[str]):
        for child in node.named_children:
            self._walk(child, ctx)

    def _walk(self, node, ctx: list[str]):
        t = node.type
        if t == "comment":
            self._pending_docs.append(self._text(node))
            return
        if t in CONTAINER_TYPES or t == "extern_c_block":
            if t == "namespace_definition":
                name_node = node.child_by_field_name("name")
                if name_node is not None:
                    ctx = ctx + [self._text(name_node)]
            self._walk_children(node, ctx)
            return
        if t in CLASS_TYPES:
            self._handle_class(node, ctx)
            return
        if t == "template_declaration":
            inner = None
            for child in node.named_children:
                if child.type != "template_parameter_list":
                    inner = child
                    break
            if inner is None:
                return
            self._pending_template = self.src[node.start_byte : inner.start_byte].decode("utf-8", errors="replace").strip()
            try:
                self._walk(inner, ctx)
            finally:
                self._pending_template = None
            return
        if t == "function_definition":
            self._handle_function(node, ctx)
            return
        if t == "enum_specifier":
            self._emit(node, "enum", ctx)
            return
        if t in ("preproc_def", "preproc_function_def"):
            self._emit_small(node, "macro", ctx)
            return
        if t == "declaration":
            if self._has_descendant(node, "function_declarator"):
                self._emit_small(node, "declaration", ctx)
                return
            self._walk_children(node, ctx)
            return
        self._walk_children(node, ctx)

    def _has_descendant(self, node, node_type: str) -> bool:
        stack = [node]
        while stack:
            n = stack.pop()
            if n.type == node_type:
                return True
            stack.extend(n.named_children)
        return False

    def _handle_class(self, node, ctx: list[str]):
        name_node = node.child_by_field_name("name")
        if name_node is None:
            self._walk_children(node, ctx)
            return
        name = self._text(name_node)
        qual = ctx + [name]
        symbol = "::".join(qual)
        kind = "class" if node.type == "class_specifier" else "struct"
        body = node.child_by_field_name("body")
        if body is None:
            self._emit_small(node, kind, qual)
        else:
            shell = self.src[node.start_byte : body.start_byte].decode("utf-8", errors="replace").rstrip()
            text = shell + "\n};"
            line_start = node.start_point[0] + 1
            line_end = body.start_point[0] + 1
            self._append_chunk(Chunk(
                path=self.path, line_start=line_start, line_end=line_end, kind=kind,
                symbol=symbol, context=list(ctx), signature=shell,
                doc_comment=self._flush_docs(), text=text,
            ))
        base_clause = None
        for child in node.named_children:
            if child.type == "base_class_clause":
                base_clause = child
                break
        if base_clause is not None:
            for base in self._descendants_of_types(base_clause, {"type_identifier"}):
                self.edges.append((symbol, self._text(base), "inherits"))
        if body is not None:
            for member in body.named_children:
                mt = member.type
                if mt == "function_definition":
                    self._handle_function(member, qual)
                elif mt in CLASS_TYPES:
                    self._handle_class(member, qual)
                elif mt == "enum_specifier":
                    self._emit(member, "enum", qual)
                elif mt == "field_declaration":
                    for tid in self._descendants_of_types(member, {"type_identifier"}):
                        self.edges.append((symbol, self._text(tid), "has-a"))
                elif mt in ("access_specifier", "comment", "preproc_def", "preproc_function_def"):
                    self._walk(member, qual)
                else:
                    self._walk(member, qual)

    def _handle_function(self, node, ctx: list[str]):
        declarator = node.child_by_field_name("declarator")
        name_path = _declarator_name_path(declarator)
        qual = ctx + name_path
        symbol = "::".join(qual)
        body = node.child_by_field_name("body")
        if body is not None:
            sig = self.src[node.start_byte : body.start_byte].decode("utf-8", errors="replace").strip()
        else:
            sig = self._text(node)
        if self._pending_template:
            sig = f"{self._pending_template} {sig}"
        doc = self._flush_docs()
        text = self._text(node)
        line_start = node.start_point[0] + 1
        line_end = node.end_point[0] + 1
        if body is not None and len(text) > LARGE_CHUNK_CHARS:
            self._emit_function_parts(node, body, symbol, qual, sig, doc, line_start)
        else:
            self._append_chunk(Chunk(
                path=self.path, line_start=line_start, line_end=line_end,
                kind="method" if len(ctx) > 1 else "function",
                symbol=symbol, context=list(ctx), signature=sig, doc_comment=doc, text=text,
            ))
        if body is not None:
            self._scan_edges(body, symbol)

    def _emit_function_parts(self, node, body, symbol, qual, sig, doc, line_start):
        parts: list[list[str]] = []
        cur: list[str] = []
        cur_len = 0
        for stmt in body.named_children:
            stext = self._text(stmt)
            if cur and cur_len + len(stext) > PART_CHARS:
                parts.append(cur)
                cur = []
                cur_len = 0
            cur.append(stext)
            cur_len += len(stext)
        if cur:
            parts.append(cur)
        line = line_start
        for i, part in enumerate(parts, 1):
            text = f"{sig} {{\n" + "\n".join(part) + "\n}"
            n_lines = sum(p.count("\n") + 1 for p in part)
            self._append_chunk(Chunk(
                path=self.path, line_start=line, line_end=line + n_lines - 1,
                kind=f"function-part", symbol=f"{symbol}#{i}/{len(parts)}",
                context=list(qual), signature=sig, doc_comment=doc if i == 1 else "", text=text,
            ))
            line += n_lines

    def _emit(self, node, kind: str, ctx: list[str]):
        name_node = node.child_by_field_name("name")
        name = self._text(name_node) if name_node is not None else ""
        qual = ctx + ([name] if name else [])
        self._append_chunk(Chunk(
            path=self.path, line_start=node.start_point[0] + 1, line_end=node.end_point[0] + 1,
            kind=kind, symbol="::".join(qual), context=list(ctx),
            signature=self._signature_of(node), doc_comment=self._flush_docs(), text=self._text(node),
        ))

    def _emit_small(self, node, kind: str, ctx: list[str]):
        self._pending_small = getattr(self, "_pending_small", [])
        self._append_small(Chunk(
            path=self.path, line_start=node.start_point[0] + 1, line_end=node.end_point[0] + 1,
            kind=kind, symbol="", context=list(ctx), signature=self._signature_of(node),
            doc_comment="", text=self._text(node),
        ))

    def _signature_of(self, node) -> str:
        first_line = self._text(node).splitlines()[0] if self._text(node) else ""
        return first_line[:200]

    def _descendants_of_types(self, node, types: set[str]):
        stack = [node]
        while stack:
            n = stack.pop()
            if n.type in types:
                yield n
            stack.extend(n.named_children)

    def _scan_edges(self, body, symbol: str):
        stack = [body]
        while stack:
            n = stack.pop()
            if n.type == "type_identifier":
                self.edges.append((symbol, self._text(n), "uses"))
            elif n.type == "call_expression":
                fn = n.child_by_field_name("function")
                name = None
                if fn is not None:
                    if fn.type in ("identifier", "field_identifier", "template_function"):
                        name = self._text(fn)
                    elif fn.type == "field_expression":
                        field = fn.child_by_field_name("field")
                        if field is not None and field.type in (
                            "identifier", "field_identifier", "template_function"
                        ):
                            name = self._text(field)
                if name:
                    if "<" in name:
                        name = name.split("<")[0]
                    self.edges.append((symbol, name, "calls"))
            stack.extend(n.named_children)

    def _append_chunk(self, chunk: Chunk):
        chunk.embed_text = _embed_text(chunk)
        self.chunks.append(chunk)

    def _append_small(self, chunk: Chunk):
        chunk.embed_text = _embed_text(chunk)
        self.small.append((chunk.line_start, chunk.line_end, chunk))

    def finish(self) -> FileResult:
        chunks = list(self.chunks)
        if self.fallback_windows is not None:
            chunks = self.fallback_windows + chunks
        if self.small:
            small_sorted = sorted(self.small, key=lambda x: x[0])
            preamble = Chunk(
                path=self.path,
                line_start=small_sorted[0][0],
                line_end=small_sorted[-1][1],
                kind="preamble",
                symbol=f"{self.path}#preamble",
                context=[],
                signature="",
                doc_comment="",
                text="\n".join(s.text for _, _, s in small_sorted),
            )
            preamble.embed_text = _embed_text(preamble)
            chunks.append(preamble)
        seen = set()
        deduped_edges = []
        for edge in self.edges:
            if edge not in seen and edge[0] != edge[1]:
                seen.add(edge)
                deduped_edges.append(edge)
        return FileResult(path=self.path, chunks=chunks, edges=deduped_edges)


def _embed_text(chunk: Chunk) -> str:
    context_str = " :: ".join(chunk.context)
    parts = []
    if chunk.doc_comment:
        parts.append(chunk.doc_comment)
    if context_str:
        parts.append(context_str)
    if chunk.symbol:
        parts.append(chunk.symbol)
    if chunk.signature:
        parts.append(chunk.signature)
    parts.append(chunk.text)
    return "\n".join(parts)
