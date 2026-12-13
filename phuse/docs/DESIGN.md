# phuse — Design (Prototype)

Umsetzung der Anforderungen aus [SPEC.md](SPEC.md). Jeder Abschnitt nennt die
getroffene Entscheidung und ihre Begründung; Abweichungen von bewährten
Produktionspfaden sind als solche markiert.

## 1. Gesamtarchitektur

```
phuse/
├── pyproject.toml          eigenes Paket, eigener Entry-Point `phuse`
├── src/phuse/
│   ├── chunker.py          tree-sitter-cpp → Symbol-Chunks + Kanten
│   ├── embedder.py         ONNX MiniLM / Hash-Fallback
│   ├── indexer.py          inkrementelles Repository-Indexing (SHA-256)
│   ├── store.py            SQLite: chunks, FTS5, embeddings, edges
│   ├── query.py            Hybrid-Retrieval (BM25 + Cosine, RRF), Graph-Expansion
│   └── cli.py              Subcommands index/q/sym/status/setup
├── tests/
└── docs/                   SPEC + DESIGN (dieses Dokument)
```

Bibliotheksebene ohne Dienst: `index_repo(store, embedder, repo)` und
`search(store, embedder, query)` sind die zwei primären API-Einsprünge; das CLI
nutzt ausschließlich diese Schicht (REQ-3, REQ-4). Ein späterer MCP-Server oder
Hook-Adapter würde dieselbe Bibliothek konsumieren.

## 2. Chunking-Entscheidungen (REQ-10 bis REQ-15)

- **Symbolgrenzen statt Fenster**: `function_definition`, `class_specifier`,
  `struct_specifier`, `enum_specifier`, Makros. Klassen werden als Shell-Chunk
  (Kopf + Felder) plus je ein Chunk pro Methode indexiert — Methoden sind die
  semantische Such-Einheit, die Klassenhülle trägt Felder und Vererbung.
- **Kontext-Stack**: Namespaces wandern als Kontext in Symbol und Embedding-Text
  (`phu::SemanticIndex::insert`), damit Embeddings Klassenpfade unterscheiden können.
- **Dokukommentare** werden als vorgelagerte Geschwister-Knoten eingesammelt und
  dem nachfolgenden Chunk zugeordnet — Doxygen-Text trägt oft die Semantik, die
  der Body nicht ausdrückt.
- **Template-Header** werden der Signatur vorangestellt, damit generische
  Funktionen über ihre Parameter findbar sind.
- **Große Funktionen** werden an `compound_statement`-Kinder-Grenzen gespalten
  (~1200 Zeichen/Teil); Schnitt liegt nie in einem Ausdruck.
- **Kleine Deklarationen** (Makros, Einzeiler) landen im Preamble-Chunk der Datei,
  damit Mini-Chunks den Index nicht verstopfen.
- **Fallback**: `tree.root_node.has_error` fügt Zeilenfenster-Chunks (80 Zeilen)
  hinzu — Makro-lastige oder absichtlich nicht-kompilierbare Dateien bleiben
  auffindbar; die Symbol-Chunks aus den geparsten Teilen bleiben erhalten.
- Bekannte Lücke: Präprozessor-Zweige (`#ifdef`) erzeugen für beide Branches
  Chunks; Deduplizierung erfolgt nur für identische Kanten, nicht für Chunks.
  Für einen Prototyp akzeptiert, im Produktionspfad über `cond`-Metadaten zu lösen.

## 3. Embeddings (REQ-25 bis REQ-27)

`Xenova/all-MiniLM-L6-v2` (quantisiertes ONNX, 384 dim) via `onnxruntime` +
`tokenizers` — bewusst ohne `sentence-transformers`/`transformers`, um die
Abhängigkeitslast klein zu halten. Mean Pooling über die Attention-Mask,
L2-Normalisierung; Cosine-Ähnlichkeit ist damit ein Dot-Product.

Embedding-Text (Reihenfolge gewichtet frühe Tokens stärker):
Dokukommentar → Namespace-Kontext → Symbol → Signatur → Body.

**Degradation**: Ohne Modell übernimmt ein deterministischer Hash-Embedder
(feature hashing, 384 dim). Er ist *nicht semantisch* — die Vektorsuche liefert
dann kein semantisches Ranking, aber FTS5 bleibt voll funktionsfähig, und Tests
laufen deterministisch ohne Modell-Download (REQ-27).

## 4. Speicher (REQ-9, REQ-28, REQ-29)

Eine SQLite-Datei pro Repo (`~/.cache/phuse/indexes/<sha1(repo-pfad)[:16]>.db`),
Tabellen: `files` (SHA-256 pro Pfad), `chunks`, `embeddings` (BLOB float32),
`edges`, `chunks_fts` (FTS5, rowid = chunk.id).

- **FTS5 statt externe Vektor-DB**: BM25 ist bei Code der stärkste Einzelsignal
  (exakte Bezeichner), und FTS5 kommt ohne Extensions/Prozesse aus.
- **Vektoren als BLOB + NumPy-Brute-Force** statt sqlite-vec/HNSW: bei der
  Zielgröße (< 50k Chunks) ist Brute-Force (< 10 ms) ausreichend, und der
  Prototyp hat keine native Extension-Abhängigkeit. Produktionspfad: `sqlite-vec`
  (drop-in für `embeddings`-Tabelle) oder HNSW jenseits von ~100k Chunks.
- **WAL + transaktionales `replace_file`**: parallele Leser (CLI + API) blockieren
  sich nicht; pro Datei wird atomar ersetzt, ein Crash hinterlässt den
  vorherigen Dateistand (REQ-28/29).

## 5. Retrieval (REQ-16 bis REQ-21)

- **Hybrid**: FTS5-Ranking (BM25) und Vektor-Ranking (Cosine) werden per
  Reciprocal Rank Fusion (k=60) kombiniert. RRF ist robust gegen
  Skalierungsunterschiede der beiden Signale und braucht kein Tuning.
- **Graph-Expansion** (REQ-16 bis REQ-19): Kanten entstehen im selben Parse-Lauf
  wie die Chunks (billig): `base_class_clause` → `inherits`, Feldtypen →
  `has-a`, `type_identifier` im Funktionskörper → `uses`, `call_expression` →
  `calls`. Auflösung gegen die Menge bekannter Klassennamen (eindeutig →
  kanonisches Symbol; sonst Rohtext). Query-Zeit: 1 Hop in beide Richtungen,
  Nachbarn mit Score × 0.5, markiert über `via` — der Nutzer sieht, warum ein
  Treffer gelistet ist. Beziehungen werden bewusst **nicht** als eigene
  Embedding-Chunks indexiert: sie blähen den Index und verdrängen echte
  Code-Treffer; die präzise Beziehungssemantik kommt aus dem Graphen.
- **Symbolebene** (`phuse sym`): exakte/LIKE-Symbolsuche über den `symbol`-Index.

## 6. CLI-Vertrag (REQ-20 bis REQ-24)

Exit-Codes 0/1/2, `--json` mit stabilen Feldern, keine Prompts. Das ist der
spätere Hook-/MCP-Contract: ein Wrapper kann dieselbe Maschinenausgabe
weiterreichen, ohne das CLI anzupassen. `phuse setup` ist der einzige
Netzwerkpfad (REQ-1, REQ-26) und überspringt vorhandene Dateien.

## 7. Bekannte Grenzen des Prototyps

- C++-Namensauflösung ist heuristisch (tree-sitter ohne Semantik); Makro-
  generierte Definitionen erscheinen als Aufruf/Text, nicht als Symbol-Chunk.
- `#ifdef`-Zweige werden doppelt indexiert (siehe §2).
- Kein Token-Budget-Limit über `k` hinaus (nur Snippet-Kappung bei 400 Zeichen).
- Kein paralleles Parsen; für Repos der Größe phu-sequential irrelevant.
