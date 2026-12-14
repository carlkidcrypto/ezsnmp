<#
.SYNOPSIS
Run integration tests for ezsnmp on Windows.

.DESCRIPTION
Native PowerShell equivalent of integration_tests/run_integration_tests.sh.
Runs test_file_descriptors.py, test_swig_perf.py --live-snmp, and the
SNMP get/walk/bulkwalk concurrency suites against a live snmpd.exe daemon.
#>
[CmdletBinding()]
param(
    [switch]$Help,
    [switch]$PreserveLogs,
    [string]$Python = 'python'
)

$ErrorActionPreference = 'Continue'

if ($Help) {
    @"
Usage: .\run_integration_tests.ps1 [OPTIONS]

Run integration tests for ezsnmp project on Windows.

Options:
  -Help                 Show this help message and exit
  -PreserveLogs         Preserve previous test logs in a timestamped folder
                        instead of deleting them
  -Python <exe>         Python executable to invoke (default: python)

Available Tests:
  - test_file_descriptors.py          File descriptor / OS handle leak tests
  - test_concurrent_stderr_capture.py Multi-threaded failing-stderr capture tests
  - test_swig_perf.py                 SWIG/C++ hot-path performance benchmarks (#1578-#1582)
  - test_snmp_get.py             SNMP get operations (2,4,8,16,32 workers)
  - test_snmp_walk.py            SNMP walk operations (2,4,8,16,32 workers)
  - test_snmp_bulkwalk.py        SNMP bulkwalk operations (2,4,8,16,32 workers)
"@ | Write-Host
    exit 0
}

function Invoke-LoggedPython {
    param(
        [string[]]$Arguments,
        [string]$LogPath
    )
    & $Python @Arguments 2>&1 | Tee-Object -FilePath $LogPath
    $script:LastPythonExitCode = $LASTEXITCODE
}

# --- Handle Previous Logs ---
$existingDirs = Get-ChildItem -Path . -Directory -Filter 'test_results_*' -ErrorAction SilentlyContinue
if ($PreserveLogs) {
    if ($existingDirs) {
        Write-Host 'Preserving previous logs...'
        foreach ($dir in $existingDirs) {
            $oldTimestamp = $dir.Name -replace '^test_results_', ''
            $prevDir = "previous_results_$oldTimestamp"
            Write-Host "  - Moving: $($dir.Name) -> $prevDir"
            Move-Item -Path $dir.FullName -Destination $prevDir
        }
        Write-Host 'Previous logs preserved.'
    } else {
        Write-Host 'No previous logs found to preserve.'
    }
} else {
    Write-Host 'Removing previous logs...'
    if ($existingDirs) {
        $existingDirs | Remove-Item -Recurse -Force
    }
}
Write-Host '--------------------------------------------------'

# --- Create output directory with timestamp ---
$timestamp = Get-Date -Format 'MM_dd_yy_HH_mm_ss_fff'
$outputDir = "test_results_$timestamp"
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null

Write-Output '=========================================='
Write-Output 'Starting Integration Tests'
Write-Output "Output directory: $outputDir"
Write-Output "Started at: $(Get-Date)"
Write-Output '=========================================='

$overallExitCode = 0

# --- Run file descriptor / OS handle leak tests ---
Write-Output ''
Write-Output "[$(Get-Date -Format 'HH:mm:ss')] Running file descriptor tests..."
$sw = [System.Diagnostics.Stopwatch]::StartNew()
Invoke-LoggedPython -Arguments @('test_file_descriptors.py', $outputDir) -LogPath (Join-Path $outputDir 'test_file_descriptors.log')
$testExitCode = $script:LastPythonExitCode
$sw.Stop()
$duration = [int]$sw.Elapsed.TotalSeconds

if ($testExitCode -eq 0) {
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] PASS: File descriptor tests completed successfully (${duration}s)"
} else {
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] FAIL: File descriptor tests failed with exit code $testExitCode (${duration}s)"
    $overallExitCode = 1
}

# --- Run concurrent failing-stderr capture tests ---
Write-Output ''
Write-Output "[$(Get-Date -Format 'HH:mm:ss')] Running concurrent failing-stderr capture tests..."
$sw = [System.Diagnostics.Stopwatch]::StartNew()
Invoke-LoggedPython -Arguments @('test_concurrent_stderr_capture.py', $outputDir) -LogPath (Join-Path $outputDir 'test_concurrent_stderr_capture.log')
$stderrTestExitCode = $script:LastPythonExitCode
$sw.Stop()
$duration = [int]$sw.Elapsed.TotalSeconds

if ($stderrTestExitCode -eq 0) {
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] PASS: Concurrent failing-stderr capture tests completed successfully (${duration}s)"
} else {
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] FAIL: Concurrent failing-stderr capture tests failed with exit code $stderrTestExitCode (${duration}s)"
    $overallExitCode = 1
}

# --- Run SWIG/C++ performance regression benchmarks (#1578-#1582) ---
Write-Output ''
Write-Output "[$(Get-Date -Format 'HH:mm:ss')] Running SWIG/C++ performance benchmarks..."
$sw = [System.Diagnostics.Stopwatch]::StartNew()
Invoke-LoggedPython -Arguments @('test_swig_perf.py', '--live-snmp', '--repeats', '100', $outputDir) -LogPath (Join-Path $outputDir 'test_swig_perf.log')
$perfExitCode = $script:LastPythonExitCode
$sw.Stop()
$duration = [int]$sw.Elapsed.TotalSeconds

if ($perfExitCode -eq 0) {
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] PASS: SWIG/C++ performance benchmarks completed successfully (${duration}s)"
} else {
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] FAIL: SWIG/C++ performance benchmarks failed with exit code $perfExitCode (${duration}s)"
    $overallExitCode = 1
}

# --- Run SNMP concurrency suites ---
$suites = @(
    @{ Label = 'SNMP get tests'; Script = 'test_snmp_get.py'; Prefix = 'test_snmp_get' },
    @{ Label = 'SNMP walk tests'; Script = 'test_snmp_walk.py'; Prefix = 'test_snmp_walk' },
    @{ Label = 'SNMP bulkwalk tests'; Script = 'test_snmp_bulkwalk.py'; Prefix = 'test_snmp_bulkwalk' }
)

foreach ($suite in $suites) {
    Write-Output ''
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] Running $($suite.Label)..."
    foreach ($workers in @(2, 4, 8, 16, 32)) {
        foreach ($mode in @('process', 'thread')) {
            $modeLabel = if ($mode -eq 'process') { 'processes' } else { 'threads' }
            Write-Output "  - [$(Get-Date -Format 'HH:mm:ss')] $($suite.Script) with $workers $modeLabel"
            $sw = [System.Diagnostics.Stopwatch]::StartNew()
            Invoke-LoggedPython -Arguments @($suite.Script, "$workers", $mode) -LogPath (Join-Path $outputDir "$($suite.Prefix)_${workers}_${mode}.log")
            $sw.Stop()
            Write-Output "    Completed in $([int]$sw.Elapsed.TotalSeconds)s"
        }
    }
    Write-Output "[$(Get-Date -Format 'HH:mm:ss')] COMPLETED: $($suite.Label)"
    Start-Sleep -Seconds 1
}

Write-Output ''
Write-Output '=========================================='
Write-Output 'All Integration Tests Completed'
Write-Output "Ended at: $(Get-Date)"
Write-Output "Results saved to: $outputDir"
Write-Output '=========================================='
exit $overallExitCode
