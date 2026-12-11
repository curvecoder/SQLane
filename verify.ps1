<#
.SYNOPSIS
    SQLTools validation pipeline: tools, formatting, configuration, build, tests, static analysis, SonarQube.
.DESCRIPTION
    Runs under Windows PowerShell 5.1 and under pwsh (Linux). Exit code 0 only if every executed step
    succeeds; a skipped step is reported as "not run".

    The strict rules (formatting, warnings as errors, clang-tidy as errors, coverage and duplication
    thresholds) apply to the files of quality/strict-files.txt and quality/strict-editor-files.txt and to
    the tests; the files of the second list are built by CMake under GCC and Clang only, so the build,
    clang-tidy and coverage judge them on Linux. The rest of the code base
    is compiled: the MFC-free files by CMake on both systems, the application by MSBuild on Windows. Every
    C++ source outside SQLTools/ThirdParty is also checked for catch blocks left empty without a comment.
.PARAMETER Preset
    CMake preset (CMakePresets.json). Default: windows-msvc on Windows, linux-gcc on Linux. The coverage
    thresholds are checked by the linux-coverage preset, and on Windows by a second build of the core with
    clang-cl (windows-coverage preset), which measures the files compiled only there; the duplication
    threshold on Windows, where Node runs.
.PARAMETER SkipApplication
    Skips the MSBuild build of the application (several minutes).
.PARAMETER SkipStaticAnalysis
    Skips clang-tidy and cppcheck.
.PARAMETER SkipSonar
    Skips the SonarQube analysis.
.PARAMETER Changed
    Fast mode for iterations, given a Git revision (e.g. HEAD or main): formatting and clang-tidy judge only
    the strict files and tests changed since that revision (committed, modified or untracked), or all of
    them when a strict or test header, .clang-format, .clang-tidy or a strict list changed. SonarQube is
    not run. Such a pass does not validate a batch: only a pass without -Changed does.
#>
[CmdletBinding()]
param(
    [string]$Preset,
    [switch]$SkipApplication,
    [switch]$SkipStaticAnalysis,
    [switch]$SkipSonar,
    [string]$Changed
)

# 'Continue': Windows PowerShell 5.1 turns the stderr of a native executable into a terminating error;
# a step's success is judged on $LASTEXITCODE.
$ErrorActionPreference = 'Continue'
$root = $PSScriptRoot
$onWindows = [System.Environment]::OSVersion.Platform -eq 'Win32NT'
if (-not $Preset) {
    if ($onWindows) { $Preset = 'windows-msvc' } else { $Preset = 'linux-gcc' }
}
$buildDir = Join-Path (Join-Path $root 'build') $Preset
$skipped = New-Object System.Collections.Generic.List[string]
# Duration of each step, printed after the step and summed up at the end of the pass (or before the
# failure), so that a slow step shows where to speed up the pass.
$timings = New-Object System.Collections.Generic.List[object]
$passClock = [System.Diagnostics.Stopwatch]::StartNew()

function Add-Timing([string]$label, [System.Diagnostics.Stopwatch]$clock) {
    $clock.Stop()
    $timings.Add([pscustomobject]@{ Step = $label; Seconds = $clock.Elapsed.TotalSeconds })
    Write-Host ('  ({0:F1} s)' -f $clock.Elapsed.TotalSeconds) -ForegroundColor DarkGray
}

function Write-Timings {
    Write-Host ''
    Write-Host "Durations ($Preset):"
    foreach ($timing in $timings) { Write-Host ('  {0,7:F1} s  {1}' -f $timing.Seconds, $timing.Step) }
    Write-Host ('  {0,7:F1} s  total' -f $passClock.Elapsed.TotalSeconds)
}

function Invoke-Step([string]$label, [scriptblock]$action) {
    Write-Host "[$label]" -ForegroundColor Cyan
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    & $action
    $exitCode = $LASTEXITCODE
    Add-Timing $label $clock
    if ($exitCode -ne 0) {
        Write-Timings
        throw "Step '$label' failed (exit code $exitCode)."
    }
}

function Skip-Step([string]$label, [string]$reason) {
    Write-Host "[$label] not run: $reason" -ForegroundColor Yellow
    $skipped.Add("$label ($reason)")
}

function Find-Tool([string]$name, [string[]]$candidates) {
    $command = Get-Command $name -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path $candidate)) { return $candidate }
    }
    return $null
}

# --- 1/7 Tools --------------------------------------------------------------------------------
Write-Host '[1/7 Tools]' -ForegroundColor Cyan
$toolsClock = [System.Diagnostics.Stopwatch]::StartNew()
$llvmBin = $null
$msbuild = $null
$hasMfc = $false
if ($onWindows) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $cppTools = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
    # The application targets the v145 toolset, so Visual Studio 2026 is preferred: one installation then
    # provides the compiler, its standard library and the clang-tidy that understands that library.
    # Among several 2026 installations (Community, Build Tools), the one that has MFC can build the application.
    $vsPath = & $vswhere -products * -version '[18.0,19.0)' -requires $cppTools 'Microsoft.VisualStudio.Component.VC.ATLMFC' `
        -property installationPath | Select-Object -First 1
    if (-not $vsPath) {
        $vsPath = & $vswhere -products * -version '[18.0,19.0)' -requires $cppTools -property installationPath |
            Select-Object -First 1
    }
    if (-not $vsPath) { $vsPath = & $vswhere -latest -products * -requires $cppTools -property installationPath }
    if (-not $vsPath) { throw 'Visual Studio with the C++ tools not found.' }
    Write-Host "  Visual Studio: $vsPath"
    if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
        # The developer environment script calls vswhere.exe by name.
        $env:PATH = $env:PATH + [System.IO.Path]::PathSeparator + (Split-Path $vswhere)
        # Ninja + MSVC need the compiler's INCLUDE, LIB and PATH, which only the developer environment provides.
        Import-Module (Join-Path $vsPath 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
        Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
    }
    $llvmBin = Join-Path $vsPath 'VC\Tools\Llvm\x64\bin'
    $msbuild = Find-Tool 'msbuild' @((Join-Path $vsPath 'MSBuild\Current\Bin\MSBuild.exe'))
    $hasMfc = [bool](Get-ChildItem (Join-Path $vsPath 'VC\Tools\MSVC\*\atlmfc\include\afxwin.h') -ErrorAction SilentlyContinue)
    # The Oracle Call Interface SDK is not part of the repository: its location is a property of the machine.
    if (-not $env:SQLTOOLS_OCI_SDK) { $env:SQLTOOLS_OCI_SDK = 'C:\Apps\instantclient_19\sdk' }
}
$hasOciSdk = $onWindows -and (Test-Path (Join-Path $env:SQLTOOLS_OCI_SDK 'include\oci.h'))

$cmake = Find-Tool 'cmake' @()
$ctest = Find-Tool 'ctest' @()
if (-not $cmake -or -not $ctest) { throw 'cmake/ctest not found.' }
$clangFormat = Find-Tool 'clang-format' @($(if ($llvmBin) { Join-Path $llvmBin 'clang-format.exe' }))
$clangTidy = Find-Tool 'clang-tidy' @($(if ($llvmBin) { Join-Path $llvmBin 'clang-tidy.exe' }))
$cppcheck = Find-Tool 'cppcheck' @($(if ($onWindows) { Join-Path $env:ProgramFiles 'Cppcheck\cppcheck.exe' }))
$gcovr = Find-Tool 'gcovr' @()
$node = if ($onWindows) { Find-Tool 'node' @() } else { $null }
$scannerCandidates = @()
if ($env:SONAR_SCANNER_HOME) { $scannerCandidates += Join-Path $env:SONAR_SCANNER_HOME 'bin\sonar-scanner.bat' }
if ($onWindows) {
    $scannerCandidates += Get-ChildItem 'C:\Tools' -Directory -Filter 'sonar-scanner-*' -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending | ForEach-Object { Join-Path $_.FullName 'bin\sonar-scanner.bat' }
}
$sonarScanner = Find-Tool 'sonar-scanner' $scannerCandidates
foreach ($tool in @(@('clang-format', $clangFormat), @('clang-tidy', $clangTidy), @('cppcheck', $cppcheck), @('sonar-scanner', $sonarScanner))) {
    if ($tool[1]) { Write-Host "  $($tool[0]): $($tool[1])" } else { Write-Host "  $($tool[0]): missing" -ForegroundColor Yellow }
}
if ($onWindows) {
    Write-Host "  MFC: $(if ($hasMfc) { 'found' } else { 'missing' })"
    Write-Host "  OCI SDK: $(if ($hasOciSdk) { $env:SQLTOOLS_OCI_SDK } else { 'missing (SQLTOOLS_OCI_SDK)' })"
}

# The files judged by the strict rules, and the tests, which are always judged. The second list holds the
# strict files of the editor, built by the presets that build the editor (GCC and Clang): the steps that
# need a build judge them there, the others everywhere.
function Read-StrictList([string]$listName) {
    $list = Join-Path (Join-Path $root 'quality') $listName
    $listed = @(Get-Content $list | Where-Object { $_ -and -not $_.StartsWith('#') })
    foreach ($file in $listed) {
        if (-not (Test-Path (Join-Path $root $file))) { throw "quality/$listName names a missing file: $file" }
    }
    return $listed
}
$editorRelative = @(Read-StrictList 'strict-editor-files.txt')
$strictRelative = @(Read-StrictList 'strict-files.txt') + $editorRelative
$strictFiles = @($strictRelative | ForEach-Object { Join-Path $root $_ })
$strictSources = @($strictFiles | Where-Object { $_ -like '*.cpp' })
$editorSources = @($editorRelative | Where-Object { $_ -like '*.cpp' } | ForEach-Object { Join-Path $root $_ })
$coreSources = @($strictSources | Where-Object { $editorSources -notcontains $_ })
$testFiles = @(Get-ChildItem (Join-Path $root 'tests') -Recurse -Include '*.cpp', '*.h' | ForEach-Object { $_.FullName })
$testSources = @($testFiles | Where-Object { $_ -like '*.cpp' })
Write-Host "  strict files: $($strictFiles.Count), test files: $($testFiles.Count)"

# Files that formatting and clang-tidy judge: all of them, or in fast mode those changed since -Changed.
$judgedFiles = @($strictFiles + $testFiles)
if ($Changed) {
    # A worktree created from Windows records a Windows path to its repository, which the git of WSL cannot
    # follow: the git of Windows, reached through WSL interop, reads it, given the Windows form of the path.
    $git = 'git'
    $gitRoot = $root
    & $git -C $gitRoot rev-parse --git-dir *> $null
    if ($LASTEXITCODE -ne 0 -and -not $onWindows -and (Get-Command 'git.exe' -ErrorAction SilentlyContinue)) {
        $git = 'git.exe'
        $gitRoot = & wslpath -w $root
    }
    $changedRelative = @(& $git -C $gitRoot diff --name-only $Changed '--')
    if ($LASTEXITCODE -ne 0) { throw "-Changed: git cannot list the files changed since '$Changed'." }
    $changedRelative += @(& $git -C $gitRoot ls-files --others --exclude-standard)
    if ($LASTEXITCODE -ne 0) { throw '-Changed: git cannot list the untracked files.' }
    $changedFiles = @($changedRelative | Where-Object { $_ } | ForEach-Object { [IO.Path]::GetFullPath((Join-Path $root $_)) })
    # A header is judged through the sources that include it, and a configuration file changes the verdict
    # on every file: either one widens the selection to all files.
    $widening = @($changedRelative | Where-Object { $_ -in @('.clang-format', '.clang-tidy') -or $_ -like 'quality/strict-*.txt' }) +
        @($judgedFiles | Where-Object { $_ -like '*.h' -and $changedFiles -contains [IO.Path]::GetFullPath($_) })
    if ($widening.Count -gt 0) {
        Write-Host "  fast mode: all files judged, changed since ${Changed}: $($widening[0])" -ForegroundColor Yellow
    } else {
        $judgedFiles = @($judgedFiles | Where-Object { $changedFiles -contains [IO.Path]::GetFullPath($_) })
        Write-Host "  fast mode: $($judgedFiles.Count) strict or test files changed since $Changed" -ForegroundColor Yellow
    }
}
Add-Timing '1/7 Tools' $toolsClock

# --- 2/7 Formatting ---------------------------------------------------------------------------
if (-not $clangFormat) {
    Skip-Step '2/7 Formatting' 'clang-format missing'
} elseif ($judgedFiles.Count -eq 0) {
    Write-Host '[2/7 Formatting] no changed file to judge' -ForegroundColor DarkGray
} else {
    Invoke-Step '2/7 Formatting (clang-format)' { & $clangFormat --dry-run --Werror $judgedFiles }
}
# Charter rule 2 on the whole code base, where clang-tidy (bugprone-empty-catch) only judges the strict files.
Invoke-Step '2/7 Empty catch blocks' { & (Join-Path (Join-Path $root 'tools') 'Test-EmptyCatch.ps1') -Root $root }

# --- 3/7 to 5/7 Configuration, build, tests ---------------------------------------------------
Invoke-Step "3/7 Configuration ($Preset)" { & $cmake --preset $Preset -DWARNINGS_AS_ERRORS=ON --log-level=WARNING }
Invoke-Step '4/7 Build of the MFC-free files (warnings as errors on the strict files)' { & $cmake --build --preset $Preset }

# The application is built with the options of its own project file: its warnings are counted, not judged.
if (-not $onWindows) {
    Write-Host '[4/7 Application] built on Windows (MFC)' -ForegroundColor DarkGray
} elseif ($SkipApplication) {
    Skip-Step '4/7 Application (MSBuild)' '-SkipApplication'
} elseif (-not $msbuild -or -not $hasMfc) {
    Skip-Step '4/7 Application (MSBuild)' 'MFC missing (Visual Studio component VC.ATLMFC)'
} elseif (-not $hasOciSdk) {
    Skip-Step '4/7 Application (MSBuild)' 'OCI SDK missing (SQLTOOLS_OCI_SDK)'
} else {
    $applicationLog = Join-Path $buildDir 'application-build.log'
    Invoke-Step '4/7 Application (MSBuild, Release x64)' {
        & $msbuild (Join-Path $root 'SQLTools\SQLTools.sln') /t:Build /p:Configuration=Release /p:Platform=x64 `
            /m /nologo /verbosity:minimal "/flp:LogFile=$applicationLog;Verbosity=normal;Encoding=UTF-8" `
            '/clp:ErrorsOnly;Summary'
    }
    $warningLine = Select-String -Path $applicationLog -Pattern '^\s*(\d+) (Warning\(s\)|Avertissement\(s\))' |
        Select-Object -Last 1
    if ($warningLine) { Write-Host "  application warnings (counted, not judged): $($warningLine.Matches[0].Groups[1].Value)" }
}

Invoke-Step '5/7 Tests' { & $ctest --preset $Preset }

# Thresholds of the charter: 85 % of the lines and 70 % of the branches of the strict files, at most 2 %
# of duplicated lines (blocks of 75 tokens or more). SonarQube Community Build does not analyze C++, so these
# checks fail the pipeline themselves.
$minimumLineCoverage = 85
$minimumBranchCoverage = 70
$maximumDuplication = 2
$minimumCloneTokens = 75

$coverageReport = Join-Path (Join-Path $root 'coverage') 'sonarqube.xml'
# Only the strict files are measured: the legacy files compiled next to them are not instrumented and
# must not dilute the figure. Headers count too, or a header-only class would be tested but never
# measured. The branches gcov adds for exceptions and destructors are not decisions of the code.
# A single filter, not one per file: gcovr resolves the real path of every .gcov file once per filter,
# which cost 80 s of file system calls under WSL with one filter per strict file.
$strictPattern = ($strictRelative | ForEach-Object { [regex]::Escape($_.Replace('\', '/')) }) -join '|'
$gcovrThresholds = @('--exclude-throw-branches', '--exclude-unreachable-branches',
    '--fail-under-line', $minimumLineCoverage, '--fail-under-branch', $minimumBranchCoverage, '--print-summary')
if ($Preset -eq 'linux-coverage') {
    if (-not $gcovr) { throw 'gcovr missing: coverage impossible for the linux-coverage preset.' }
    New-Item -ItemType Directory -Force (Split-Path $coverageReport) | Out-Null
    # gcov writes a .gcov file for every source and header a .gcda file touches into its working directory,
    # which gcovr derives from --gcov-object-directory. On the Windows drive seen from WSL those writes took
    # 125 s; in a Linux temporary directory they take 20 s. The sources are compiled with absolute paths, so
    # gcov finds them from there. gcovr runs gcov once at a time per working directory, so -j gains nothing.
    $gcovWorkDir = Join-Path ([System.IO.Path]::GetTempPath()) "sqlane-gcov-$([guid]::NewGuid())"
    New-Item -ItemType Directory $gcovWorkDir | Out-Null
    try {
        Invoke-Step '5/7 Coverage (gcovr)' {
            & $gcovr --root $root --filter "(?:$strictPattern)$" --gcov-object-directory $gcovWorkDir `
                $gcovrThresholds --sonarqube $coverageReport $buildDir
        }
    } finally {
        Remove-Item -Recurse -Force $gcovWorkDir
    }
} elseif ($onWindows) {
    # The files compiled only under Windows (DPAPI and BCrypt ciphers, VirtualAlloc arena) escape the
    # linux-coverage pass: the core is built a second time, by clang-cl with instrumentation, and held to
    # the same thresholds. No report goes to SonarQube, which does not analyze C++: the thresholds judge.
    if (-not $gcovr) { throw 'gcovr missing (python -m pip install gcovr): Windows coverage impossible.' }
    $coveragePreset = 'windows-coverage'
    $coverageBuildDir = Join-Path (Join-Path $root 'build') $coveragePreset
    $pathBeforeCoverage = $env:PATH
    # clang-cl and llvm-cov come with Visual Studio, outside the PATH of its developer environment.
    $env:PATH = $llvmBin + [System.IO.Path]::PathSeparator + $env:PATH
    try {
        Invoke-Step "5/7 Coverage configuration ($coveragePreset)" {
            & $cmake --preset $coveragePreset -DWARNINGS_AS_ERRORS=ON --log-level=WARNING
        }
        Invoke-Step '5/7 Coverage build (clang-cl)' { & $cmake --build --preset $coveragePreset }
        # The counters of a previous pass would add up with this one.
        Get-ChildItem $coverageBuildDir -Recurse -Filter '*.gcda' | Remove-Item
        Invoke-Step '5/7 Coverage tests' { & $ctest --preset $coveragePreset }
        # gcov writes its .gcov files into its working directory, derived from --gcov-object-directory,
        # which gcovr wants on the drive of the sources.
        $gcovWorkDir = Join-Path $coverageBuildDir 'gcov-work'
        if (Test-Path $gcovWorkDir) { Remove-Item -Recurse -Force $gcovWorkDir }
        New-Item -ItemType Directory $gcovWorkDir | Out-Null
        Invoke-Step '5/7 Coverage (gcovr, llvm-cov gcov)' {
            & $gcovr --root $root --filter "(?:$strictPattern)$" --gcov-executable 'llvm-cov gcov' `
                --gcov-object-directory $gcovWorkDir $gcovrThresholds $coverageBuildDir
        }
    } finally {
        $env:PATH = $pathBeforeCoverage
    }
} else {
    Write-Host '[5/7 Coverage] checked by the linux-coverage preset' -ForegroundColor DarkGray
}

# Duplication does not depend on the OS: it is checked once, where Node and the jscpd of package.json run.
# Comments are skipped: every file opens with the same GPL notice, which is licence text, not duplicated code.
if ($onWindows) {
    $jscpd = Join-Path $root 'node_modules/jscpd/run-jscpd.js'
    if (-not $node -or -not (Test-Path $jscpd)) {
        Skip-Step '5/7 Duplication' 'jscpd missing (npm install)'
    } else {
        Push-Location $root
        Invoke-Step '5/7 Duplication (jscpd)' {
            # Through node and not npx: npx.cmd passes the file list to cmd.exe, whose 8191-character command
            # line the list of strict files outgrew.
            & $node $jscpd --format cpp --formats-exts 'cpp:cpp,h' --min-tokens $minimumCloneTokens `
                --threshold $maximumDuplication --skip-comments --reporters console ($strictRelative + 'tests')
        }
        Pop-Location
    }
} else {
    Write-Host '[5/7 Duplication] checked on Windows' -ForegroundColor DarkGray
}

# --- 6/7 Static analysis ----------------------------------------------------------------------
# One clang-tidy process per file, as many at a time as there are processors: a single process analyzes its
# files one after the other. Windows PowerShell 5.1 has no ForEach-Object -Parallel, hence processes whose
# output goes to files, printed once the file is analyzed. The step fails if any file fails.
function Invoke-ClangTidy([string[]]$sources) {
    $logDir = Join-Path $buildDir 'clang-tidy'
    New-Item -ItemType Directory -Force $logDir | Out-Null
    $maxRunning = [Math]::Max(1, [Environment]::ProcessorCount)
    $running = New-Object System.Collections.Generic.List[object]
    $failed = New-Object System.Collections.Generic.List[string]
    $next = 0
    while ($next -lt $sources.Count -or $running.Count -gt 0) {
        while ($next -lt $sources.Count -and $running.Count -lt $maxRunning) {
            $source = $sources[$next]
            $log = Join-Path $logDir ('{0:D3}' -f $next)
            # The MSVC compilation database contains options the clang-cl driver does not know
            # (/external:anglebrackets): this diagnostic concerns the command line, not the analyzed code.
            # Start-Process joins its arguments with spaces, so a path with spaces is quoted here.
            $arguments = @('-p', $buildDir, '--quiet', '--extra-arg=-Wno-unused-command-line-argument', $source) |
                ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }
            $process = Start-Process -FilePath $clangTidy -ArgumentList $arguments -NoNewWindow -PassThru `
                -RedirectStandardOutput "$log.out" -RedirectStandardError "$log.err"
            # Without a handle taken while the process runs, Windows PowerShell 5.1 reports no exit code.
            if ($onWindows) { $null = $process.Handle }
            $running.Add([pscustomobject]@{ Source = $source; Process = $process; Log = $log })
            $next++
        }
        $finished = @($running | Where-Object { $_.Process.HasExited })
        if ($finished.Count -eq 0) {
            Start-Sleep -Milliseconds 100
            continue
        }
        foreach ($run in $finished) {
            $run.Process.WaitForExit()
            [void]$running.Remove($run)
            $diagnostics = Get-Content "$($run.Log).out" -Raw
            if ($run.Process.ExitCode -ne 0) {
                $failed.Add($run.Source)
                Write-Host "  clang-tidy failed (exit code $($run.Process.ExitCode)): $($run.Source)" -ForegroundColor Red
                $errors = Get-Content "$($run.Log).err" -Raw
                if ($errors) { Write-Host $errors.TrimEnd() }
            }
            if ($diagnostics) { Write-Host $diagnostics.TrimEnd() }
        }
    }
    if ($failed.Count -gt 0) {
        Write-Host "  clang-tidy failed on $($failed.Count) of $($sources.Count) files:" -ForegroundColor Red
        $failed | ForEach-Object { Write-Host "    $_" -ForegroundColor Red }
        $global:LASTEXITCODE = 1
    } else {
        $global:LASTEXITCODE = 0
    }
}

if ($SkipStaticAnalysis) {
    Skip-Step '6/7 Static analysis' '-SkipStaticAnalysis'
} else {
    if ($clangTidy) {
        # A file built by some compilers only (the editor and its tests need compat/winapi, written for GCC and
        # Clang) is analyzed where it is built: without its compilation command, clang-tidy cannot compile it.
        $builtFiles = @{}
        foreach ($entry in (Get-Content (Join-Path $buildDir 'compile_commands.json') -Raw | ConvertFrom-Json)) {
            $file = if ([IO.Path]::IsPathRooted($entry.file)) { $entry.file } else { Join-Path $entry.directory $entry.file }
            $builtFiles[[IO.Path]::GetFullPath($file)] = $true
        }
        $candidates = @($judgedFiles | Where-Object { $_ -like '*.cpp' })
        $analyzed = @($candidates | Where-Object { $builtFiles.ContainsKey([IO.Path]::GetFullPath($_)) })
        foreach ($source in @($candidates | Where-Object { $analyzed -notcontains $_ })) {
            Write-Host "  not built by $Preset, analyzed by the presets that build it: $source" -ForegroundColor DarkGray
        }
        if ($analyzed.Count -eq 0) {
            Write-Host '[6/7 clang-tidy] no changed source to analyze' -ForegroundColor DarkGray
        } else {
            Invoke-Step "6/7 clang-tidy ($($analyzed.Count) files, $([Environment]::ProcessorCount) at a time)" {
                Invoke-ClangTidy $analyzed
            }
        }
    } else {
        Skip-Step '6/7 clang-tidy' 'missing'
    }
    if ($cppcheck) {
        # Parallel jobs, and a build folder per file set (build/, ignored by Git) where cppcheck keeps the
        # results of the files whose content and options have not changed since the previous pass.
        $cppcheckOptions = @('--enable=warning,performance,portability,style', '--std=c++17', '--error-exitcode=1', '--quiet',
            '-j', [Environment]::ProcessorCount)
        $cppcheckCore = Join-Path $buildDir 'cppcheck-core'
        $cppcheckEditor = Join-Path $buildDir 'cppcheck-editor'
        New-Item -ItemType Directory -Force $cppcheckCore, $cppcheckEditor | Out-Null
        Invoke-Step '6/7 cppcheck' {
            & $cppcheck $cppcheckOptions "--cppcheck-build-dir=$cppcheckCore" -I (Join-Path $root 'SQLTools') $coreSources
        }
        # The editor files read their headers as the build does: compat/winapi first, for "stdafx.h".
        if ($editorSources.Count -gt 0) {
            Invoke-Step '6/7 cppcheck (editor)' {
                & $cppcheck $cppcheckOptions "--cppcheck-build-dir=$cppcheckEditor" `
                    -I (Join-Path (Join-Path $root 'compat') 'winapi') -I (Join-Path $root 'SQLTools') $editorSources
            }
        }
    } else {
        Skip-Step '6/7 cppcheck' 'missing'
    }
}

# --- 7/7 SonarQube ----------------------------------------------------------------------------
$token = $env:SONAR_TOKEN
$tokenFile = Join-Path $root '.sonar-token'
if (-not $token -and (Test-Path $tokenFile)) { $token = (Get-Content $tokenFile -Raw).Trim() }
$sonarHost = $env:SONAR_HOST_URL
if (-not $sonarHost) { $sonarHost = 'http://localhost:9000' }

if ($Changed) {
    Skip-Step '7/7 SonarQube' "fast mode, -Changed $Changed"
} elseif ($SkipSonar) {
    Skip-Step '7/7 SonarQube' '-SkipSonar'
} elseif (-not $sonarScanner) {
    Skip-Step '7/7 SonarQube' 'sonar-scanner missing'
} elseif (-not $token) {
    Skip-Step '7/7 SonarQube' 'no token (SONAR_TOKEN or .sonar-token)'
} else {
    $sonarArgs = @(
        "-Dsonar.host.url=$sonarHost",
        "-Dsonar.token=$token",
        '-Dsonar.qualitygate.wait=true')
    # The report comes from the last linux-coverage pass run in this folder, which may predate the code.
    if (Test-Path $coverageReport) {
        $sonarArgs += "-Dsonar.coverageReportPaths=$coverageReport"
        Write-Host "  coverage report sent: written $((Get-Item $coverageReport).LastWriteTime) by a linux-coverage pass"
    } else {
        Write-Host '  no coverage report sent: no linux-coverage pass has run in this folder' -ForegroundColor Yellow
    }
    Push-Location $root
    Invoke-Step '7/7 SonarQube' { & $sonarScanner $sonarArgs }
    Pop-Location
    Write-Host 'QUALITY GATE STATUS: PASSED' -ForegroundColor Green
}

Write-Timings
Write-Host ''
if ($skipped.Count -eq 0) {
    Write-Host "verify.ps1 ($Preset): all steps succeeded." -ForegroundColor Green
} else {
    Write-Host "verify.ps1 ($Preset): executed steps succeeded. Steps not run:" -ForegroundColor Yellow
    $skipped | ForEach-Object { Write-Host "  - $_" -ForegroundColor Yellow }
    Write-Host 'Do not conclude without reporting this to the user.' -ForegroundColor Yellow
}
if ($Changed) {
    Write-Host "Fast mode (-Changed $Changed): formatting and clang-tidy judged $($judgedFiles.Count) of $($strictFiles.Count + $testFiles.Count) files and SonarQube did not run." -ForegroundColor Yellow
    Write-Host 'This pass does not validate a batch: run verify.ps1 without -Changed before concluding.' -ForegroundColor Yellow
}
