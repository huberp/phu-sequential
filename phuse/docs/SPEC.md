# phuse — Spec (Prototype)

Anforderungen an die lokale semantische Codesuche. Testbare Anforderungen mit
stabilen `REQ-`-Ankern; jeder Fakt hat hier genau einen Besitzer.

## 1. Scope

- REQ-1: phuse läuft vollständig lokal; Netzwerkzugriffe erfolgen ausschließlich im Befehl `phuse setup` (Modell-Download).
- REQ-2: Alle Artefakte (Code, Tests, Spec, Design) liegen ausschließlich unter `phuse/`; auf Repository-Top-Level wird nichts ergänzt.
- REQ-3: Die Bibliotheksebene (`phuse.store`, `phuse.indexer`, `phuse.query`, `phuse.chunker`, `phuse.embedder`) stellt die vollständige Funktionalität bereit; das CLI ist eine dünne Schicht darüber.
- REQ-4: Es gibt keinen Netzwerkdienst (kein REST, kein Daemon als Voraussetzung).

## 2. Indexing

- REQ-5: `phuse index` indiziert nur Dateien, deren SHA-256 sich gegenüber dem Index geändert hat (inkrementell); unveränderte Dateien erzeugen keine Embedding-Neuberechnung.
- REQ-6: `phuse index --full` baut den Index vollständig neu.
- REQ-7: Gelöschte Quelldateien werden aus dem Index entfernt.
- REQ-8: Indiziert werden Dateien mit Endungen `.cpp .cc .cxx .c .h .hh .hpp .hxx .ipp .inl`; ausgeschlossen sind `.gitignore`-Einträge (Name), `build`-artige Verzeichnisse und `.git`/`.github`/`node_modules`.
- REQ-9: Der Index liegt außerhalb des Repositories (`~/.cache/phuse/indexes/<repo-hash>.db`).

## 3. Chunking

- REQ-10: Chunks entsprechen Symbolgrenzen (Funktionen, Methoden, Klassen/Structs als Shell, Enums, Makros), nicht festen Tokenfenstern.
- REQ-11: Doxygen-/`//`-Kommentare unmittelbar vor einer Definition werden dem Chunk zugeordnet.
- REQ-12: Chunk-Text für Embeddings enthält Dokukommentar, Namespace-Kontext, Symbol und Signatur vor dem Body.
- REQ-13: Funktionen über der Größengrenze (2000 Zeichen) werden an Statement-Grenzen in Teil-Chunks mit fortlaufender Nummerierung (`symbol#i/n`) gespalten.
- REQ-14: Kleine Deklarationen (Makros, Einzeiler-Deklarationen, kleine Enums) werden pro Datei zu einem Preamble-Chunk zusammengefasst.
- REQ-15: Bei Parser-Fehlern wird die Datei zusätzlich als Zeilenfenster-Chunks (Fallback) indexiert; die Datei wird nicht verworfen.

## 4. Beziehungen

- REQ-16: Aus dem AST werden Kanten extrahiert: `inherits` (Basisklassen), `has-a` (Feldtypen), `uses` (Typvorkommen in Funktionskörpern), `calls` (Aufrufe von Bezeichnern).
- REQ-17: Kantenziele werden auf bekannte Klassennamen aufgelöst, wenn dies eindeutig möglich ist; sonst bleibt der Rohtext stehen.
- REQ-18: `phuse q` erweitert die Top-Treffer standardmäßig um einen Hop über die Kanten in beide Richtungen; Erweiterungstreffer sind über das Feld `via` gekennzeichnet und skalieren den Score um den Faktor 0.5.
- REQ-19: `--no-expand` deaktiviert die Graph-Expansion.

## 5. Query

- REQ-20: `phuse q <query>` kombiniert FTS5-BM25 und Vektor-Cosine-Ähnlichkeit per Reciprocal Rank Fusion (k=60).
- REQ-21: `phuse q` gibt Treffer als `path:line: symbol [kind] score` aus; `--json` liefert `path`, `line_start`, `symbol`, `kind`, `score`, `via`, `snippet` (max. 400 Zeichen).
- REQ-22: `phuse sym <name>` findet Chunks per exaktem oder Teilstring-Symbolmatch.
- REQ-23: Exit-Codes: 0 bei Treffern/OK, 1 ohne Treffer, 2 bei Fehlern.
- REQ-24: `--json`-Ausgaben sind maschinenlesbar und nicht-interaktiv (keine Prompts, kein TTY-Zwang).

## 6. Embeddings

- REQ-25: Das Standard-Embedding-Modell ist `all-MiniLM-L6-v2` (quantisiertes ONNX, 384 Dimensionen), geladen aus `~/.cache/phuse/models/`.
- REQ-26: `phuse setup` lädt Tokenizer und Modell nach `~/.cache/phuse/models/`; vorhandene Dateien werden nicht erneut geladen.
- REQ-27: Fehlt das Modell, degradiert phuse mit einer Warnung auf stderr auf einen deterministischen Hash-Embedder; `--strict` beendet stattdessen mit Exit-Code 2.

## 7. Robustheit

- REQ-28: Die SQLite-Datenbank läuft im WAL-Modus; Datei-Ersetzung im Index erfolgt transaktional.
- REQ-29: Parse-, Embedding- oder DB-Fehler führen nie zu stillschweigend falschen Ergebnissen: Fehler brechen den Vorgang mit Exit-Code 2 ab bzw. werden pro Datei im Fallback-Pfad (REQ-15) behandelt.
