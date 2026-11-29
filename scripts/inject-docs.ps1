$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$specPath = Join-Path $repoRoot 'spec/README.md'
$moduleMapPath = Join-Path $repoRoot 'docs/module-map.md'

[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
# Keep the session-start payload parallel to the Bash hook.
if (!(Test-Path -LiteralPath $specPath) -or !(Test-Path -LiteralPath $moduleMapPath)) {
    $context = 'Project documentation not found in current directory.'
} else {
    $specToc = Get-Content -LiteralPath $specPath -Raw -Encoding utf8
    $moduleMap = Get-Content -LiteralPath $moduleMapPath -Raw -Encoding utf8
    $context = @"
## Project Documentation

### Specification TOC (full details in spec/*.md)
$specToc

### Module Map — Quick Reference
$moduleMap

### Navigation
The specs and architectures are split into sub-docs for efficiency. Use:
- grep -n "^## " spec/*.md to find spec sections
- grep -n "^### " docs/architecture/*.md to find architecture subsections
- docs/README.md and spec/README.md are TOCs; they link to the actual content files
"@
}

@{ additionalContext = $context } | ConvertTo-Json -Compress -Depth 3
