<#
.SYNOPSIS
    Fails when a file about to be published holds a folder of the build machine or a private term.

.DESCRIPTION
    A release must not tell where, or by whom, it was built. The compiler and the linker can write the
    folders of the build machine into an executable (__FILE__, path of the PDB), and a copied text file can
    hold a user name. This check reads every file of the folder to publish, as bytes, and looks for:
      - the parent folder of the repository, which also covers the repository itself;
      - the profile folder of the current user (USERPROFILE);
      - each non-empty line of the optional private terms file, which never enters the repository.
    Each term is looked for with both slash directions, in UTF-8 and in UTF-16LE (at even and odd
    offsets), without regard to case.

    Runs under Windows PowerShell 5.1 and under pwsh. Exit code 1 when a file holds a term, 0 otherwise.
    The terms of the private file are not echoed: the report gives their line number.

.PARAMETER Path
    Folder whose files are about to be archived and published.

.PARAMETER Root
    Repository root. Default: the parent folder of this script.

.PARAMETER PrivateTermsFile
    Optional file of private terms, one per line. Default: .tidhold\release-private-terms.txt in the
    profile folder of the current user.

.EXAMPLE
    powershell -NoProfile -File tools/Test-PackageTraces.ps1 -Path __Package/SQLane_3.0.0_x64
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)] [string] $Path,
    [string] $Root,
    [string] $PrivateTermsFile
)

$ErrorActionPreference = 'Stop'
# Not default values of the parameters: Windows PowerShell 5.1 leaves $PSScriptRoot empty there under -File.
if (-not $Root) { $Root = Split-Path -Parent $PSScriptRoot }
if (-not $PrivateTermsFile -and $env:USERPROFILE) {
    $PrivateTermsFile = Join-Path $env:USERPROFILE '.tidhold\release-private-terms.txt'
}

# A term is a label for the report and the text to look for.
$terms = New-Object System.Collections.Generic.List[object]
function Add-Term([string]$label, [string]$text) {
    $trimmed = $text.Trim().TrimEnd('\', '/')
    # A term of one or two characters would match by chance in any binary file: it says nothing.
    if ($trimmed.Length -lt 3) { return }
    $terms.Add([pscustomobject]@{ Label = $label; Text = $trimmed })
}

$repository = [IO.Path]::GetFullPath($Root)
Add-Term 'the parent folder of the repository' (Split-Path -Parent $repository.TrimEnd('\', '/'))
if ($env:USERPROFILE) { Add-Term 'the profile folder of the user (USERPROFILE)' $env:USERPROFILE }
if ($PrivateTermsFile -and (Test-Path -LiteralPath $PrivateTermsFile -PathType Leaf)) {
    $lineNumber = 0
    foreach ($line in [IO.File]::ReadAllLines($PrivateTermsFile, [Text.Encoding]::UTF8)) {
        $lineNumber++
        Add-Term "line $lineNumber of the private terms file" $line
    }
}

# Every spelling of a term that a file can hold: both slash directions, then the term as it is and in
# lower and upper case, so that a non-ASCII letter is found in either case even in the UTF-8 byte search.
function Get-Spellings([string]$text) {
    $forms = @($text, $text.Replace('\', '/'), $text.Replace('/', '\'))
    $spellings = foreach ($form in $forms) { $form; $form.ToLowerInvariant(); $form.ToUpperInvariant() }
    return $spellings | Select-Object -Unique
}

# ISO-8859-1 maps each byte to the character of the same code: the UTF-8 bytes of a term become a string
# that IndexOf can find in the bytes of a file read the same way.
$latin1 = [Text.Encoding]::GetEncoding(28591)
$searches = foreach ($term in $terms) {
    $spellings = @(Get-Spellings $term.Text)
    [pscustomobject]@{
        Label = $term.Label
        Utf8  = @($spellings | ForEach-Object { $latin1.GetString([Text.Encoding]::UTF8.GetBytes($_)) })
        Utf16 = $spellings
    }
}

function Test-Contains([string]$haystack, [string[]]$needles) {
    foreach ($needle in $needles) {
        if ($haystack.IndexOf($needle, [StringComparison]::OrdinalIgnoreCase) -ge 0) { return $true }
    }
    return $false
}

$folder = (Resolve-Path -LiteralPath $Path).Path
$findings = 0
foreach ($file in Get-ChildItem -LiteralPath $folder -Recurse -File -Force) {
    $bytes = [IO.File]::ReadAllBytes($file.FullName)
    $asBytes = $latin1.GetString($bytes)
    # A UTF-16LE string can start at an odd offset in an archive or a resource: read both alignments.
    $asUtf16Even = [Text.Encoding]::Unicode.GetString($bytes)
    $asUtf16Odd = if ($bytes.Length -gt 1) { [Text.Encoding]::Unicode.GetString($bytes, 1, $bytes.Length - 1) } else { '' }
    $relative = $file.FullName.Substring($folder.Length).TrimStart('\', '/')
    foreach ($search in $searches) {
        $inUtf8 = Test-Contains $asBytes $search.Utf8
        $inUtf16 = (Test-Contains $asUtf16Even $search.Utf16) -or (Test-Contains $asUtf16Odd $search.Utf16)
        if ($inUtf8 -or $inUtf16) {
            Write-Host "$relative holds $($search.Label)" -ForegroundColor Red
            $findings++
        }
    }
}

if ($findings -gt 0) {
    Write-Host "$findings trace(s) of the build machine in $folder" -ForegroundColor Red
    exit 1
}
Write-Host "No trace of the build machine in $folder ($($terms.Count) term(s) checked)"
exit 0
