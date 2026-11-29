$ErrorActionPreference = 'Stop'
$maxChars = 8000
$repoRoot = Split-Path -Parent $PSScriptRoot
$rulesPath = Join-Path $PSScriptRoot 'contextual-doc-topics.tsv'
$moduleMapPath = Join-Path $repoRoot 'docs/module-map.md'

[Console]::InputEncoding = [System.Text.UTF8Encoding]::new($false)
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
$inputJson = [Console]::In.ReadToEnd()
if ([string]::IsNullOrWhiteSpace($inputJson)) {
    throw 'Expected a JSON hook payload.'
}

$event = $inputJson | ConvertFrom-Json
if ($event.prompt -isnot [string] -or $event.transformedPrompt -isnot [string]) {
    throw 'Expected prompt and transformedPrompt strings.'
}
$prompt = [string]$event.prompt
if ([string]::IsNullOrWhiteSpace($prompt)) {
    [Console]::Out.WriteLine('{}')
    exit 0
}
$prompt = $prompt.ToLowerInvariant()

$pointers = @()
$seenFiles = @()
# Keep Windows routing aligned with the Bash hook through the shared rules file.
foreach ($line in Get-Content -LiteralPath $rulesPath -Encoding utf8) {
    if ([string]::IsNullOrWhiteSpace($line) -or $line.StartsWith('#')) {
        continue
    }

    $fields = $line -split "`t", 3
    if ($fields.Count -ne 3) {
        throw "Invalid contextual documentation rule: $line"
    }
    $pattern, $file, $hint = $fields
    $filePath = Join-Path $repoRoot $file
    if (!(Test-Path -LiteralPath $filePath) -or $seenFiles -contains $file) {
        continue
    }
    if ([regex]::IsMatch($prompt, "(?i)\b(?:$pattern)\b")) {
        $pointers += "- $file ($hint)"
        $seenFiles += $file
    }
}

$rows = @()
$moduleLines = @(Get-Content -LiteralPath $moduleMapPath -Encoding utf8)
foreach ($line in $moduleLines) {
    if ($line -match '^\|\s*(M\d{2})\s') {
        $moduleId = $Matches[1]
        if ($prompt -match "(?i)\b$moduleId\b") {
            $rows += $line
        }
    }
}

$context = ''
if ($rows.Count -gt 0) {
    $context += "## Module rows (docs/module-map.md)`n`n"
    $context += (($moduleLines | Select-Object -Skip 8 -First 2) -join "`n") + "`n"
    $context += ($rows -join "`n") + "`n`n"
}
if ($pointers.Count -gt 0) {
    $context += "## Relevant docs (do not read whole files)`n"
    $context += ($pointers -join "`n") + "`n"
}
if ([string]::IsNullOrEmpty($context)) {
    [Console]::Out.WriteLine('{}')
    exit 0
}

$context += "`nRead only needed ranges: grep -n '^##' <file>, then view with view_range.`n"
if ($context.Length -gt $maxChars) {
    $context = $context.Substring(0, $maxChars) + "`n... (truncated)`n"
}

# Preserve runtime-generated context and the original transformed prompt verbatim.
@{ modifiedTransformedPrompt = $event.transformedPrompt + "`n`n" + $context } | ConvertTo-Json -Compress -Depth 3
