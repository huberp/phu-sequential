param(
    [ValidateSet('PowerShell', 'Bash')]
    [string]$Platform = 'PowerShell',
    [string]$Bash = 'bash'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Push-Location $root
try {
    function Invoke-ContextHook([string]$prompt, [string]$transformed) {
        $event = @{ prompt = $prompt; transformedPrompt = $transformed } | ConvertTo-Json -Compress
        if ($Platform -eq 'Bash') {
            $output = $event | & $Bash ./scripts/inject-contextual-docs.sh
        } else {
            $output = $event | & pwsh -NoLogo -NoProfile -NonInteractive -File ./scripts/inject-contextual-docs.ps1
        }
        if ($LASTEXITCODE -ne 0) {
            throw "$Platform hook failed with exit code $LASTEXITCODE"
        }
        return ($output | ConvertFrom-Json -AsHashtable)
    }

    $original = "Prompt $([char]0x03BB) $([char]::ConvertFromUtf32(0x1F3B9)) with `"quotes`"`n<runtime>kept</runtime>`n"
    $solo = Invoke-ContextHook 'solo lane M28' $original
    if (!$solo.modifiedTransformedPrompt.StartsWith($original + "`n`n") -or
        !$solo.modifiedTransformedPrompt.Contains('spec/03-sequencer-lanes.md') -or
        !$solo.modifiedTransformedPrompt.Contains('| M28 Host trace')) {
        throw 'Solo context, module row, or original transformed prompt is missing.'
    }

    $installer = Invoke-ContextHook 'Windows installer packaging' 'Original'
    if (!$installer.modifiedTransformedPrompt.Contains('spec/23-installers.md') -or
        !$installer.modifiedTransformedPrompt.Contains('docs/architecture/13-installers.md')) {
        throw 'Installer documentation pointers are missing.'
    }

    $unmatched = Invoke-ContextHook 'gardening' $original
    if ($unmatched.Count -ne 0) {
        throw 'Unmatched prompts must remain unchanged.'
    }
    Write-Output "$Platform contextual hook tests passed."
} finally {
    Pop-Location
}
