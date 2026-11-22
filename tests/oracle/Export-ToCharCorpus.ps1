<#
.SYNOPSIS
    Regenerates the TO_CHAR reference corpus that tests/ToCharCorpusTests.cpp replays.
.DESCRIPTION
    Connects to an Oracle database with SQL*Plus, renders every value with every format model through
    TO_CHAR, and writes one tab-separated file per kind next to this script:

        ToCharNumber.tsv       nls  model  expected  bytes
        ToCharDate.tsv         model  expected  Y M D h m s
        ToCharTimestamp.tsv    model  expected  Y M D h m s fsec
        ToCharTimestampTz.tsv  model  expected  Y M D h m s fsec tzh tzm region

    The database only produces the corpus: the corpus is committed, and verify.ps1 replays it without a
    database, under Windows and under Linux.

    The expected text is never the last column: SQL*Plus has to trim the blanks that pad each spooled line
    to its line size (TRIMSPOOL), which would also take the trailing blanks of MONTH, DAY, MI or PR.
    "bytes" is the hexadecimal DUMP of the NUMBER, so the corpus also checks the SqlNumber decoder.
    "region" is empty for a numeric offset.

    The session is pinned to AMERICAN_AMERICA. A model Oracle refuses for a value is left out of the
    corpus and listed on the console, with its error code.
.PARAMETER ConnectString
    user/password@host:port/service. Default: the SQLTOOLS_TEST_CONNECT environment variable, read from
    the process and then from the user's environment. It is written to the standard input of SQL*Plus,
    never to its command line.
.PARAMETER SqlPlus
    SQL*Plus executable. Default: sqlplus from the PATH (an Instant Client has none: use an Oracle Home).
#>
[CmdletBinding()]
param(
    [string]$ConnectString,
    [string]$SqlPlus = 'sqlplus'
)

$ErrorActionPreference = 'Stop'

if (-not $ConnectString) {
    $ConnectString = $env:SQLTOOLS_TEST_CONNECT
}
if (-not $ConnectString) {
    $ConnectString = [Environment]::GetEnvironmentVariable('SQLTOOLS_TEST_CONNECT', 'User')
}
if (-not $ConnectString) {
    throw 'No connect string: pass -ConnectString or set SQLTOOLS_TEST_CONNECT.'
}

# ---- corpus contents ----

$numberValues = @(
    '0', '1', '-1', '7', '12', '-12', '0.5', '-0.5', '0.05', '0.0123', '0.001', '-0.0001', '0.995', '5.5',
    '100', '1234', '1234.5678', '-1234.5', '999.96', '9.996', '99999', '1234567.891', '-1234567.891',
    '123456789012', '1.5E120', '1E-5',
    # Where TM leaves the fixed notation: 64 characters.
    '1E62', '1E63', '1E64', '-1E63', '1E-62', '1.234E-61', '-1E-70', '1E-130', '9.99E125',
    '12345678901234567890123456789012345678', '0.333333333333333333333333333333333333333',
    '-123456789012345678901234567890123.45678'
)

# The decimal and group characters, as NLS_NUMERIC_CHARACTERS spells them.
$numericCharacters = @('.,', ', ')

$numberModels = @(
    '9', '99', '9999', '99999999999999', '0', '0000', '9990', '09999',
    '9.99', '0.99', '90.99', '99.9', '.99', '9999.99', '9999.', '9999.9', '999.9',
    '9G999G999D99', '9G999D99', '9,999,999.99', '99,999', '999,999,999,999',
    '$9,999.99', '$9999', 'L9999', 'L9G999D99',
    'S9999', '9999S', 'S9999.99', '9999.99S', 'S0.99',
    '9999MI', '9999.99MI', '9999PR', '9999.99PR',
    'B9999', 'B9999.99', 'B90.99',
    'FM9999.99', 'FM9.99', 'FM0.00', 'FM999,999.99', 'FM$9,999.99', 'FMS9999', 'FM9999MI', 'FM9999PR',
    'FM9999.', 'FM9990.99',
    '9999V99', '99V999', 'S9999V99',
    '9EEEE', '9.9EEEE', '9.99EEEE', '9.999999EEEE', 'S9.99EEEE', '9.99EEEES', 'FM9.9EEEE', 'FM9.99EEEE',
    'TM', 'TM9', 'tm'
)

# SYYYY-MM-DD HH24:MI:SS. The ISO week boundaries (2021-01-03, 2024-12-30), the switch from the Julian to
# the Gregorian calendar (1582-10-04 is followed by 1582-10-15) and a year before Christ.
$dateValues = @(
    '2024-03-05 14:07:09', '2024-01-01 00:00:00', '2023-12-31 23:59:59', '2021-01-03 00:00:00',
    '2024-12-30 00:00:00', '2000-02-29 00:00:00', '1999-09-09 09:09:09', '1582-10-04 00:00:00',
    '1582-10-15 00:00:00', '0001-01-01 00:00:00', '-0044-03-15 12:00:00'
)

$dateModels = @(
    'YYYY-MM-DD HH24:MI:SS', 'DD/MM/YYYY', 'DD-MON-RR', 'DD.MM.YYYY', 'YYYYMMDD',
    'SYYYY', 'YYYY', 'YYY', 'YY', 'Y', 'Y,YYY', 'RRRR', 'RR',
    'IYYY', 'IYY', 'IY', 'I', 'IW', 'WW', 'W', 'D', 'DD', 'DDD', 'Q', 'CC', 'SCC', 'J',
    'DAY', 'Day', 'day', 'DY', 'Dy', 'dy',
    'MONTH', 'Month', 'month', 'MON', 'Mon', 'mon', 'MM', 'RM', 'Rm', 'rm',
    'HH', 'HH12', 'HH24', 'MI', 'SS', 'SSSSS',
    'AM', 'am', 'Am', 'A.M.', 'a.m.', 'PM', 'P.M.', 'AD', 'ad', 'A.D.', 'BC', 'B.C.', 'b.c.',
    'FMDD-MON-YYYY', 'FMMonth DD, YYYY', 'Day, DD Month YYYY', 'FMDay, DD Month YYYY', 'FMDD FMMonth YYYY',
    'DD "of" Month', 'HH:MI:SS AM', 'YYYY-MM-DD"T"HH24:MI:SS', 'FMHH24:MI:SS', 'FMHH:MI AM',
    'Dy DD-Mon-YY', 'fmdd/mm/yyyy', 'FMJ', 'FMIW', 'FMDDD', 'FMWW', 'FMCC', 'FMRM'
)

# SYYYY-MM-DD HH24:MI:SS.FF9
$timestampValues = @(
    '2024-03-05 14:07:09.123456789', '2024-01-01 00:00:00.000000000', '2023-12-31 23:59:59.999999999',
    '2024-03-05 14:07:09.000500000', '-0044-03-15 12:00:00.500000000'
)

$timestampModels = @(
    'YYYY-MM-DD HH24:MI:SS.FF', 'YYYY-MM-DD HH24:MI:SS.FF3', 'HH24:MI:SS.FF6',
    'FF', 'FF1', 'FF2', 'FF3', 'FF6', 'FF9', 'SSXFF', 'HH24:MI:SSXFF3', 'DD-MON-YYYY HH:MI:SS.FF AM',
    'FMSS.FF', 'FMFF3'
)

# SYYYY-MM-DD HH24:MI:SS.FF9 TZR: numeric offsets, a negative offset under one hour, and regions in and
# out of daylight-saving time.
$timestampTzValues = @(
    '2024-03-05 14:07:09.123456789 +05:30', '2024-03-05 14:07:09.123456789 -05:30',
    '2024-03-05 14:07:09.123456789 -00:30', '2024-03-05 14:07:09.123456789 +00:00',
    '2024-03-05 14:07:09.123456789 +14:00', '2024-03-05 14:07:09.123456789 Europe/Paris',
    '2024-07-01 09:00:00.000000000 Europe/Paris', '2024-03-05 14:07:09.123456789 America/St_Johns'
)

$timestampTzModels = @(
    'YYYY-MM-DD HH24:MI:SS.FF TZR', 'YYYY-MM-DD HH24:MI:SS.FF3 TZH:TZM', 'TZH:TZM', 'TZH', 'TZM', 'TZR',
    'tzr', 'HH24:MI TZR', 'FMTZH:TZM', 'TZHTZM'
)

# ---- SQL generation ----

function ConvertTo-SqlLiteral([string]$text) {
    "'" + $text.Replace("'", "''") + "'"
}

# A numbered row source over a list of strings: (i, v), in list order.
function New-ListSource([string]$name, [string[]]$items, [string]$type = 'sys.odcivarchar2list') {
    $literals = ($items | ForEach-Object { ConvertTo-SqlLiteral $_ }) -join ', '
    "  $name AS (SELECT ROWNUM AS i, COLUMN_VALUE AS v FROM TABLE($type($literals)))"
}

# A refused model is not an error of the export: the function hands back the error code in place of the
# text, and the post-processing drops the row and reports it.
$refusedMarker = '!ORA'

# The components of a datetime, as the columns after "expected" spell them.
$dateComponents = @(
    "TO_NUMBER(TO_CHAR(vals.v, 'SYYYY'))", "TO_NUMBER(TO_CHAR(vals.v, 'MM'))",
    "TO_NUMBER(TO_CHAR(vals.v, 'DD'))", "TO_NUMBER(TO_CHAR(vals.v, 'HH24'))",
    "TO_NUMBER(TO_CHAR(vals.v, 'MI'))", "TO_NUMBER(TO_CHAR(vals.v, 'SS'))"
) -join " || CHR(9) || "
$fractionComponent = "TO_NUMBER(TO_CHAR(vals.v, 'FF9'))"
$zoneComponents = @(
    'EXTRACT(TIMEZONE_HOUR FROM vals.v)', 'EXTRACT(TIMEZONE_MINUTE FROM vals.v)',
    "NULLIF(EXTRACT(TIMEZONE_REGION FROM vals.v), 'UNKNOWN')"
) -join " || CHR(9) || "

# One corpus query: WITH FUNCTION to_text, the model and value sources, the select list.
function New-CorpusQuery([string]$valueType, [string]$toChar, [string[]]$sources, [string]$selectList,
                         [string]$from, [string]$orderBy) {
    @"
WITH
  FUNCTION to_text(v $valueType, fmt VARCHAR2, nls VARCHAR2) RETURN VARCHAR2 IS
  BEGIN
    RETURN $toChar;
  EXCEPTION
    WHEN OTHERS THEN
      RETURN '$refusedMarker' || SQLCODE;
  END;
$($sources -join ",`n")
SELECT $selectList
FROM $from
ORDER BY $orderBy
/
"@
}

# PL/SQL's TIMESTAMP is TIMESTAMP(6): the unconstrained subtypes keep the nine fractional digits.
$queries = [ordered]@{
    'ToCharNumber' = New-CorpusQuery 'NUMBER' `
        "TO_CHAR(v, fmt, 'NLS_NUMERIC_CHARACTERS=''' || nls || ''' NLS_CURRENCY=''$''')" `
        @((New-ListSource 'nls' $numericCharacters), (New-ListSource 'models' $numberModels),
          (New-ListSource 'vals' $numberValues 'sys.odcinumberlist')) `
        ("nls.v || CHR(9) || models.v || CHR(9) || to_text(vals.v, models.v, nls.v) || CHR(9) || " +
         "SUBSTR(DUMP(vals.v, 16), INSTR(DUMP(vals.v, 16), ': ') + 2)") `
        'nls CROSS JOIN models CROSS JOIN vals' 'nls.i, models.i, vals.i'
    'ToCharDate' = New-CorpusQuery 'DATE' 'TO_CHAR(v, fmt)' `
        @((New-ListSource 'models' $dateModels),
          ((New-ListSource 'texts' $dateValues) + ",`n  vals AS (SELECT i, TO_DATE(v, 'SYYYY-MM-DD HH24:MI:SS') AS v FROM texts)")) `
        "models.v || CHR(9) || to_text(vals.v, models.v, NULL) || CHR(9) || $dateComponents" `
        'models CROSS JOIN vals' 'models.i, vals.i'
    'ToCharTimestamp' = New-CorpusQuery 'TIMESTAMP_UNCONSTRAINED' 'TO_CHAR(v, fmt)' `
        @((New-ListSource 'models' $timestampModels),
          ((New-ListSource 'texts' $timestampValues) + ",`n  vals AS (SELECT i, TO_TIMESTAMP(v, 'SYYYY-MM-DD HH24:MI:SS.FF9') AS v FROM texts)")) `
        "models.v || CHR(9) || to_text(vals.v, models.v, NULL) || CHR(9) || $dateComponents || CHR(9) || $fractionComponent" `
        'models CROSS JOIN vals' 'models.i, vals.i'
    'ToCharTimestampTz' = New-CorpusQuery 'TIMESTAMP_TZ_UNCONSTRAINED' 'TO_CHAR(v, fmt)' `
        @((New-ListSource 'models' $timestampTzModels),
          ((New-ListSource 'texts' $timestampTzValues) + ",`n  vals AS (SELECT i, TO_TIMESTAMP_TZ(v, 'SYYYY-MM-DD HH24:MI:SS.FF9 TZR') AS v FROM texts)")) `
        ("models.v || CHR(9) || to_text(vals.v, models.v, NULL) || CHR(9) || $dateComponents || CHR(9) || " +
         "$fractionComponent || CHR(9) || $zoneComponents") `
        'models CROSS JOIN vals' 'models.i, vals.i'
}

$headers = @{
    'ToCharNumber'      = "# nls`tmodel`texpected`tbytes"
    'ToCharDate'        = "# model`texpected`tY`tM`tD`th`tm`ts"
    'ToCharTimestamp'   = "# model`texpected`tY`tM`tD`th`tm`ts`tfsec"
    'ToCharTimestampTz' = "# model`texpected`tY`tM`tD`th`tm`ts`tfsec`ttzh`ttzm`tregion"
}

# ---- run ----

$work = Join-Path ([IO.Path]::GetTempPath()) ('tochar-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
$keepWork = $false
try {
    $script = New-Object System.Text.StringBuilder
    [void]$script.AppendLine(@'
SET ECHO OFF
SET FEEDBACK OFF
SET HEADING OFF
SET PAGESIZE 0
SET LINESIZE 32767
SET TRIMSPOOL ON
SET TERMOUT OFF
SET TAB OFF
SET VERIFY OFF
SET DEFINE OFF
SET SQLBLANKLINES ON
WHENEVER SQLERROR EXIT FAILURE
WHENEVER OSERROR EXIT FAILURE
ALTER SESSION SET NLS_LANGUAGE = AMERICAN;
ALTER SESSION SET NLS_TERRITORY = AMERICA;
ALTER SESSION SET NLS_CALENDAR = GREGORIAN;
ALTER SESSION SET NLS_NUMERIC_CHARACTERS = '.,';
ALTER SESSION SET NLS_CURRENCY = '$';
'@)
    [void]$script.AppendLine("SPOOL `"$(Join-Path $work 'version.txt')`"")
    [void]$script.AppendLine('SELECT version_full FROM product_component_version WHERE product LIKE ''Oracle%'' AND ROWNUM = 1;')
    [void]$script.AppendLine('SPOOL OFF')
    foreach ($name in $queries.Keys) {
        [void]$script.AppendLine("SPOOL `"$(Join-Path $work "$name.txt")`"")
        [void]$script.AppendLine($queries[$name])
        [void]$script.AppendLine('SPOOL OFF')
    }
    [void]$script.AppendLine('EXIT SUCCESS')
    $scriptPath = Join-Path $work 'corpus.sql'
    [IO.File]::WriteAllText($scriptPath, $script.ToString().Replace("`r`n", "`n").Replace("`n", "`r`n"),
                            [Text.Encoding]::ASCII)

    # The connect string goes through the standard input. Windows PowerShell opens that pipe with a UTF-8
    # writer that sends a byte order mark first, which SQL*Plus reads as part of the first line: that
    # line is left empty, and SQL*Plus only reports it as an unknown command.
    $startInfo = New-Object System.Diagnostics.ProcessStartInfo
    $startInfo.FileName = $SqlPlus
    $startInfo.Arguments = '-S -L /nolog'
    $startInfo.UseShellExecute = $false
    $startInfo.RedirectStandardInput = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.EnvironmentVariables['NLS_LANG'] = 'AMERICAN_AMERICA.AL32UTF8'
    $process = [Diagnostics.Process]::Start($startInfo)
    $stdin = [Text.Encoding]::ASCII.GetBytes(
        "`r`nWHENEVER SQLERROR EXIT FAILURE`r`nCONNECT $ConnectString`r`n@`"$scriptPath`"`r`n")
    $process.StandardInput.BaseStream.Write($stdin, 0, $stdin.Length)
    $process.StandardInput.BaseStream.Close()
    $console = $process.StandardOutput.ReadToEnd()
    $process.WaitForExit()
    if (0 -ne $process.ExitCode) {
        # The spool files hold the error messages that TERMOUT OFF keeps off the console.
        $keepWork = $true
        throw ("SQL*Plus failed (exit code $($process.ExitCode)), spool files kept in ${work}:`n" +
               $console.Replace($ConnectString, '<connect string>'))
    }

    $utf8 = New-Object System.Text.UTF8Encoding($false)
    $version = ([IO.File]::ReadAllText((Join-Path $work 'version.txt'), $utf8)).Trim()
    Write-Host "Oracle $version"

    foreach ($name in $queries.Keys) {
        $expectedColumn = if ('ToCharNumber' -eq $name) { 2 } else { 1 }
        $modelColumn = $expectedColumn - 1
        $kept = New-Object System.Collections.Generic.List[string]
        $kept.Add("# Generated by tests/oracle/Export-ToCharCorpus.ps1 from Oracle $version, AMERICAN_AMERICA.")
        $kept.Add($headers[$name])
        $refused = [ordered]@{}
        foreach ($line in [IO.File]::ReadAllLines((Join-Path $work "$name.txt"), $utf8)) {
            if ('' -eq $line) {
                continue
            }
            $columns = $line.Split("`t")
            if ($columns[$expectedColumn].StartsWith($refusedMarker)) {
                $key = "$($columns[$modelColumn]) ($($columns[$expectedColumn].Substring(1)))"
                $refused[$key] = 1 + [int]$refused[$key]
                continue
            }
            $kept.Add($line)
        }
        $target = Join-Path $PSScriptRoot "$name.tsv"
        [IO.File]::WriteAllText($target, (($kept -join "`r`n") + "`r`n"), $utf8)
        Write-Host ("{0}.tsv: {1} cases" -f $name, ($kept.Count - 2))
        foreach ($key in $refused.Keys) {
            Write-Host ("  refused: {0}, {1} value(s)" -f $key, $refused[$key])
        }
    }
}
finally {
    if (-not $keepWork) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
