<#
.SYNOPSIS
    Fails when a catch block of the C++ sources holds nothing, not even a comment.

.DESCRIPTION
    The project charter (rule 2) forbids a silent catch: a block that tolerates an exception must say
    why, and what the caller sees. clang-tidy enforces it (bugprone-empty-catch) on the strict files
    only; this check covers every C++ source of the repository outside SQLTools/ThirdParty.

    A block counts as documented when it holds a comment, even with no statement. A catch written inside
    a comment or a string literal is not a catch and is ignored. A catch on a #define line is checked
    like any other: the macro's block must carry the comment.

    Runs under Windows PowerShell 5.1 and under pwsh. Exit code 1 when a block is found, 0 otherwise.

.PARAMETER Root
    Repository root. Default: the parent folder of this script.

.EXAMPLE
    powershell -NoProfile -File tools/Test-EmptyCatch.ps1
#>
[CmdletBinding()]
param(
    [string] $Root
)

$ErrorActionPreference = 'Stop'
# Not a default value of the parameter: Windows PowerShell 5.1 leaves $PSScriptRoot empty there under -File.
if (-not $Root) { $Root = Split-Path -Parent $PSScriptRoot }

$sourceFolders = @('SQLTools', 'sqlt-launcher', 'tests')
$excluded = [IO.Path]::DirectorySeparatorChar + 'ThirdParty' + [IO.Path]::DirectorySeparatorChar
$extensions = @('.cpp', '.h', '.hpp', '.inl')

# Comments, string and character literals. Blanked out, at the same length and keeping the line breaks,
# so that a "catch" inside them is not taken for code and positions stay those of the original text.
$noise = [regex]'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\\n])*"|''(?:\\.|[^''\\\n])*'''
$catch = [regex]'\bcatch\s*\((?:[^()]|\([^()]*\))*\)\s*\{'

function Get-Blanked([string]$text) {
    return $noise.Replace($text, { param($m) [regex]::Replace($m.Value, '[^\n]', ' ') })
}

# The position just past the brace that closes the block opened before $start, in the blanked text.
function Get-BlockEnd([string]$blanked, [int]$start) {
    $depth = 1
    $i = $start
    while ($i -lt $blanked.Length -and $depth -gt 0) {
        $c = $blanked[$i]
        if ($c -eq '{') { $depth++ } elseif ($c -eq '}') { $depth-- }
        $i++
    }
    return $i
}

$found = New-Object System.Collections.Generic.List[string]
foreach ($folder in $sourceFolders) {
    $path = Join-Path $Root $folder
    if (-not (Test-Path $path)) { continue }
    $files = Get-ChildItem $path -Recurse -File |
        Where-Object { $extensions -contains $_.Extension.ToLowerInvariant() -and $_.FullName -notlike "*$excluded*" }
    foreach ($file in $files) {
        $text = [IO.File]::ReadAllText($file.FullName)
        if ($text -notmatch 'catch') { continue }
        $blanked = Get-Blanked $text
        foreach ($m in $catch.Matches($blanked)) {
            $bodyStart = $m.Index + $m.Length
            $bodyEnd = Get-BlockEnd $blanked $bodyStart
            # Blank in the blanked text but not in the original: the block holds only comments.
            if ($blanked.Substring($bodyStart, $bodyEnd - 1 - $bodyStart).Trim()) { continue }
            if ($text.Substring($bodyStart, $bodyEnd - 1 - $bodyStart).Trim()) { continue }
            $line = ([regex]::Matches($text.Substring(0, $m.Index), "`n")).Count + 1
            $relative = $file.FullName.Substring($Root.Length).TrimStart('\', '/').Replace('\', '/')
            $found.Add("${relative}:${line}")
        }
    }
}

if ($found.Count -gt 0) {
    Write-Host "Empty catch blocks (rule 2: say in the block why the exception is tolerated):" -ForegroundColor Red
    $found | ForEach-Object { Write-Host "  $_" }
    exit 1
}
Write-Host '  no empty catch block'
exit 0
