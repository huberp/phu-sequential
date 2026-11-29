#!/usr/bin/env bash
# inject-contextual-docs.sh
# userPromptTransformed hook: add relevant navigation hints to the model-facing prompt.
# stdout: {"modifiedTransformedPrompt": "..."} or {} when nothing matches.
# Token policy: never inline large docs; emit module-map rows and file pointers, capped at MAX_CHARS.
# Portable to bash 3.2 (macOS): no associative arrays. Requires jq.

set -euo pipefail

MAX_CHARS=8000
TOPIC_RULES_FILE="scripts/contextual-doc-topics.tsv"

INPUT=$(cat)
if [ -z "$INPUT" ]; then
  echo "Expected a JSON hook payload." >&2
  exit 1
fi
PROMPT=$(printf '%s' "$INPUT" | jq -er 'if (.prompt | type) == "string" and (.transformedPrompt | type) == "string" then .prompt else error("Expected prompt and transformedPrompt strings") end' | tr '[:upper:]' '[:lower:]')
if [ -z "$PROMPT" ]; then
  echo '{}'
  exit 0
fi

has_word() { printf '%s' "$PROMPT" | grep -Eqiw "$1"; }

OUT=""
POINTERS=""
while IFS=$'\t' read -r words file hint || [[ -n "${words:-}" ]]; do
  [[ -z "${words:-}" || "$words" == \#* ]] && continue
  hint=${hint%$'\r'}
  [ -f "$file" ] || continue
  if has_word "$words"; then
    case "$POINTERS" in *"$file"*) continue ;; esac
    POINTERS+="- $file ($hint)"$'\n'
  fi
done < "$TOPIC_RULES_FILE"

ROWS=""
while IFS= read -r row; do
  row=${row%$'\r'}
  if [[ "$row" =~ ^\|[[:space:]]*(M[0-9]{2})[[:space:]] ]]; then
    id=${BASH_REMATCH[1]}
    if has_word "$id"; then
      ROWS+="$row"$'\n'
    fi
  fi
done < docs/module-map.md

if [ -z "$POINTERS" ] && [ -z "$ROWS" ]; then
  echo '{}'
  exit 0
fi

if [ -n "$ROWS" ]; then
  OUT+="## Module rows (docs/module-map.md)"$'\n\n'
  OUT+=$(sed -n '9,10p' docs/module-map.md)$'\n'"$ROWS"$'\n'
fi
if [ -n "$POINTERS" ]; then
  OUT+="## Relevant docs (do not read whole files)"$'\n'"$POINTERS"
fi
OUT+=$'\n'"Read only needed ranges: grep -n '^##' <file>, then view with view_range."$'\n'

if [ "${#OUT}" -gt "$MAX_CHARS" ]; then
  OUT="${OUT:0:$MAX_CHARS}"$'\n... (truncated)\n'
fi

# Preserve runtime-generated context and the original transformed prompt verbatim.
jq -n --argjson event "$INPUT" --arg ctx "$OUT" \
  '{modifiedTransformedPrompt: ($event.transformedPrompt + "\n\n" + $ctx)}'
