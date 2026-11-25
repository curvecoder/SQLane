<#
.SYNOPSIS
    Writes the inventory of every file changed since the original SQLTools 2.5 build 5 sources.

.DESCRIPTION
    Compares two commits (by default the import of the original sources and HEAD) and classifies
    each file by the share of its original lines that are still present. The result is a Markdown
    file meant to be published with the modified program, next to NOTICE.md and
    docs/changes-from-original.md.

    The classification is measured, not declared: lines are compared ignoring whitespace and blank
    lines, so a file only re-indented or converted to another line ending is not counted as
    rewritten. Reformatting that rewraps lines still counts as changed lines (see the method section
    of the generated file).

.PARAMETER Base
    Commit holding the original sources. Default: 526881c, the import of SQLTools 2.5 build 5.

.PARAMETER Target
    Commit to describe. Default: HEAD.

.PARAMETER OutputPath
    Markdown file to write. Default: docs/changes-inventory.md, relative to the repository root.

.EXAMPLE
    powershell -NoProfile -File tools/Export-ChangeInventory.ps1
#>
[CmdletBinding()]
param(
    [string] $Base = '526881c',
    [string] $Target = 'HEAD',
    [string] $OutputPath = 'docs/changes-inventory.md'
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Share of the original lines still present at or above which a file counts as patched rather than
# partially rewritten, and below which it counts as largely rewritten.
$PatchedThreshold = 0.9
$RewrittenThreshold = 0.5

$Areas = @(
    @{ Prefix = 'SQLTools/ThirdParty/'; Name = 'Bibliothèques tierces (SQLTools/ThirdParty)' },
    @{ Prefix = 'SQLTools/'; Name = 'Application (SQLTools)' },
    @{ Prefix = 'sqlt-launcher/'; Name = 'Lanceur (sqlt-launcher)' },
    @{ Prefix = 'sqlqkref/'; Name = 'Aide de référence SQL (sqlqkref)' },
    @{ Prefix = 'tests/'; Name = 'Tests' },
    @{ Prefix = 'docs/'; Name = 'Documentation' },
    @{ Prefix = ''; Name = 'Outillage et harnais qualité' }
)

$Categories = @(
    'Intact',
    'Forme seule (blancs, fins de ligne)',
    'Corrigé ou complété',
    'Partiellement réécrit',
    'Largement réécrit',
    'Binaire ou UTF-16, non mesuré',
    'Ajouté',
    'Supprimé'
)

function Invoke-Git {
    # The git options are passed as one array: given one by one, a function would read -M or -z as
    # its own parameters.
    param([string[]] $Arguments)
    $output = & git -c core.quotepath=off @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "git $($Arguments -join ' ') a échoué (code $LASTEXITCODE)."
    }
    return $output
}

function Get-ZeroSeparatedFields {
    param([string[]] $Arguments)
    # With -z, git separates records by NUL; PowerShell still splits any embedded newline, so the
    # lines are joined back before splitting on NUL.
    $text = (Invoke-Git $Arguments) -join "`n"
    return , ($text -split "`0")
}

function Get-AreaName {
    param([string] $Path)
    foreach ($area in $Areas) {
        if ($Path.StartsWith($area.Prefix, [StringComparison]::Ordinal)) {
            return $area.Name
        }
    }
    throw "Aucune zone ne couvre $Path."
}

# Rename detection is off: every source file starts with the same GPL header, which made git pair a
# deleted file with an unrelated new one. A moved file is listed as deleted and added.
function Get-LineStatistics {
    # Added and deleted lines per path, differences of whitespace only ignored.
    $fields = Get-ZeroSeparatedFields @('diff', '--numstat', '-z', '--no-renames', '-w', '--ignore-blank-lines', $Base, $Target)
    $statistics = @{}
    foreach ($record in $fields) {
        if ($record -eq '') { continue }
        $parts = $record -split "`t"
        $path = $parts[2]
        $isBinary = $parts[0] -eq '-'
        $statistics[$path] = [pscustomobject]@{
            IsBinary = $isBinary
            Added = if ($isBinary) { 0 } else { [int] $parts[0] }
            Deleted = if ($isBinary) { 0 } else { [int] $parts[1] }
        }
    }
    return $statistics
}

function Get-ChangedFile {
    $fields = Get-ZeroSeparatedFields @('diff', '--name-status', '-z', '--no-renames', $Base, $Target)
    $changes = [System.Collections.Generic.List[object]]::new()
    for ($index = 0; $index + 1 -lt $fields.Count; $index += 2) {
        $changes.Add([pscustomobject]@{ Status = $fields[$index]; Path = $fields[$index + 1] })
    }
    return $changes
}

function Get-OriginalLineCount {
    param([string] $Path)
    # Blank lines are counted: numstat counts them too inside a changed hunk.
    return @(Invoke-Git @('cat-file', '-p', "${Base}:$Path")).Count
}

function Resolve-Category {
    param([string] $Status, [object] $Statistics, [int] $OriginalLines)
    if ($Status -eq 'A') { return 'Ajouté' }
    if ($Status -eq 'D') { return 'Supprimé' }
    if ($Statistics.IsBinary) { return 'Binaire ou UTF-16, non mesuré' }
    if ($Statistics.Added -eq 0 -and $Statistics.Deleted -eq 0) { return 'Forme seule (blancs, fins de ligne)' }
    if ($OriginalLines -eq 0) { return 'Corrigé ou complété' }

    $kept = ($OriginalLines - $Statistics.Deleted) / $OriginalLines
    if ($kept -ge $PatchedThreshold) { return 'Corrigé ou complété' }
    if ($kept -ge $RewrittenThreshold) { return 'Partiellement réécrit' }
    return 'Largement réécrit'
}

function New-InventoryEntry {
    param([object] $Change, [hashtable] $LineStatistics)
    $statistics = $LineStatistics[$Change.Path]
    if ($null -eq $statistics) {
        # Only a file whose sole difference is whitespace can be missing from the -w numstat.
        $statistics = [pscustomobject]@{ IsBinary = $false; Added = 0; Deleted = 0 }
    }
    $originalLines = 0
    if ($Change.Status -ne 'A' -and -not $statistics.IsBinary) {
        $originalLines = Get-OriginalLineCount $Change.Path
    }
    if ($Change.Status -eq 'D') {
        $statistics = [pscustomobject]@{ IsBinary = $statistics.IsBinary; Added = 0; Deleted = $originalLines }
    }
    $category = Resolve-Category $Change.Status $statistics $originalLines
    return [pscustomobject]@{
        Path = $Change.Path
        Area = Get-AreaName $Change.Path
        Category = $category
        OriginalLines = $originalLines
        Kept = [Math]::Max(0, $originalLines - $statistics.Deleted)
        Added = $statistics.Added
        Deleted = $statistics.Deleted
        IsBinary = $statistics.IsBinary
    }
}

function Format-Percentage {
    param([object] $Entry)
    if ($Entry.IsBinary -or $Entry.OriginalLines -eq 0) { return '' }
    return '{0:0} %' -f (100.0 * $Entry.Kept / $Entry.OriginalLines)
}

function Format-Inventory {
    param([object[]] $Entries, [hashtable] $IntactByArea, [string] $TargetDescription)
    $culture = [Globalization.CultureInfo]::InvariantCulture
    $builder = [System.Text.StringBuilder]::new()
    $null = $builder.AppendLine('# Inventaire des fichiers modifiés depuis SQLTools 2.5 build 5')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine('> Fichier généré par `tools/Export-ChangeInventory.ps1` : ne pas le modifier à la main, le régénérer.')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine("- Sources d'origine : commit ``$Base`` (import tel que reçu de SQLTools 2.5 build 5, © 1997-2015 Aleksey Kochetov).")
    $null = $builder.AppendLine("- Version décrite : $TargetDescription.")
    $null = $builder.AppendLine('- Le pourquoi de chaque changement est dans [changes-from-original.md](changes-from-original.md).')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine('## Méthode')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine('Chaque fichier est comparé à sa version d''origine ligne à ligne, en ignorant les différences de blancs et les changements limités à des lignes vides. « Conservé » est la part des lignes d''origine encore présentes. Un fichier déplacé apparaît comme supprimé puis ajouté.')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine(('- **Corrigé ou complété** : au moins {0:0} % des lignes d''origine conservées.' -f (100 * $PatchedThreshold)))
    $null = $builder.AppendLine(('- **Partiellement réécrit** : de {0:0} % à {1:0} % conservées.' -f (100 * $RewrittenThreshold), (100 * $PatchedThreshold)))
    $null = $builder.AppendLine(('- **Largement réécrit** : moins de {0:0} % conservées.' -f (100 * $RewrittenThreshold)))
    $null = $builder.AppendLine('- **Forme seule** : seuls les blancs ou les fins de ligne diffèrent.')
    $null = $builder.AppendLine('- **Binaire ou UTF-16, non mesuré** : images, et fichiers de ressources `.rc` enregistrés en UTF-16, que git compare comme des binaires.')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine('Limite : une ligne reformatée (coupée autrement, renommée) compte comme supprimée puis ajoutée. Un fichier passé au formateur `clang-format` peut donc paraître plus réécrit que sa logique ne l''est ; la catégorie mesure le texte, pas le comportement.')
    $null = $builder.AppendLine()

    $null = $builder.AppendLine('## Synthèse')
    $null = $builder.AppendLine()
    $null = $builder.AppendLine('| Zone | ' + ($Categories -join ' | ') + ' |')
    $null = $builder.AppendLine('|---|' + (($Categories | ForEach-Object { '---:' }) -join '|') + '|')
    foreach ($area in $Areas) {
        $areaEntries = @($Entries | Where-Object { $_.Area -eq $area.Name })
        $intact = 0
        if ($IntactByArea.ContainsKey($area.Name)) { $intact = $IntactByArea[$area.Name] }
        if ($areaEntries.Count -eq 0 -and $intact -eq 0) { continue }
        $cells = foreach ($category in $Categories) {
            if ($category -eq 'Intact') { $intact }
            else { @($areaEntries | Where-Object { $_.Category -eq $category }).Count }
        }
        $null = $builder.AppendLine("| $($area.Name) | " + ($cells -join ' | ') + ' |')
    }
    $null = $builder.AppendLine()

    $null = $builder.AppendLine('## Détail par zone')
    foreach ($area in $Areas) {
        $areaEntries = @($Entries | Where-Object { $_.Area -eq $area.Name } | Sort-Object Path)
        if ($areaEntries.Count -eq 0) { continue }
        $null = $builder.AppendLine()
        $null = $builder.AppendLine("### $($area.Name)")
        $null = $builder.AppendLine()
        $null = $builder.AppendLine('| Fichier | Catégorie | Lignes d''origine | Conservé | Ajoutées | Supprimées |')
        $null = $builder.AppendLine('|---|---|---:|---:|---:|---:|')
        foreach ($entry in $areaEntries) {
            $original = if ($entry.Category -eq 'Ajouté' -or $entry.IsBinary) { '' } else { $entry.OriginalLines.ToString($culture) }
            $null = $builder.AppendLine("| ``$($entry.Path)`` | $($entry.Category) | $original | $(Format-Percentage $entry) | $($entry.Added) | $($entry.Deleted) |")
        }
    }
    return $builder.ToString()
}

$repositoryRoot = (Invoke-Git @('rev-parse', '--show-toplevel') | Select-Object -First 1)
$previousEncoding = [Console]::OutputEncoding
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
try {
    $targetHash = Invoke-Git @('rev-parse', '--short', $Target) | Select-Object -First 1
    $targetDate = Invoke-Git @('log', '-1', '--format=%cs', $Target) | Select-Object -First 1
    $targetDescription = "commit ``$targetHash`` du $targetDate"

    $lineStatistics = Get-LineStatistics
    $changes = Get-ChangedFile
    $entries = @(foreach ($change in $changes) { New-InventoryEntry $change $lineStatistics })

    $touched = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($change in $changes) { $null = $touched.Add($change.Path) }
    $intactByArea = @{}
    foreach ($path in Invoke-Git @('ls-tree', '-r', '--name-only', $Base)) {
        if ($touched.Contains($path)) { continue }
        $area = Get-AreaName $path
        if (-not $intactByArea.ContainsKey($area)) { $intactByArea[$area] = 0 }
        $intactByArea[$area]++
    }

    $markdown = Format-Inventory $entries $intactByArea $targetDescription
}
finally {
    [Console]::OutputEncoding = $previousEncoding
}

$destination = [IO.Path]::GetFullPath([IO.Path]::Combine($repositoryRoot, $OutputPath))
$content = ($markdown -replace "`r?`n", "`r`n")
[IO.File]::WriteAllText($destination, $content, [System.Text.UTF8Encoding]::new($false))
Write-Output "Inventaire écrit dans $destination ($($entries.Count) fichiers modifiés, ajoutés ou supprimés)."
