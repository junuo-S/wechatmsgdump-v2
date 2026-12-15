#Requires -Version 5.1
<#
.SYNOPSIS
    Builds and runs the msgui smoke harness against a decrypted database.

.DESCRIPTION
    Wraps `msgui_smoke.exe` (Coding/tests/msgui/smoke.cpp), which loads msgui.dll
    and forwards its arguments to MsgMainExec:
        --db <file> --wait-ready --open-first | --open-index N | --search K
        --contacts --contact-index N --person <account> --screenshot <out.png>
        --self-test

    Never point --db at a database you are not allowed to read, and never commit
    screenshots or databases produced by this script (build/ is ignored by git).

.EXAMPLE
    ./ui_smoke.ps1 -Db "$env:WECHATMSGDUMP_VIEW_DB" -WaitReady -OpenFirst -Screenshot "$env:TEMP\\viewer.png"
#>
param(
    [string]$Db,
    [string]$Screenshot,
    [switch]$WaitReady,
    [switch]$OpenFirst,
    [int]$OpenIndex = -1,
    [string]$Search,
    [switch]$Contacts,
    [int]$ContactIndex = -1,
    [string]$Person,
    [switch]$SelfTest,
    [switch]$NoBuild,
    [string]$BuildDir,
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

if (-not $BuildDir) {
    $repoRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
    foreach ($candidate in @("build-debug", "build-release", "build")) {
        $path = Join-Path $repoRoot $candidate
        if (Test-Path (Join-Path $path "output\\bin\\msgui_smoke.exe")) {
            $BuildDir = $path
            break
        }
    }
    if (-not $BuildDir) { $BuildDir = Join-Path $repoRoot "build-debug" }
}
$smoke = Join-Path $BuildDir "output\\bin\\msgui_smoke.exe"

# MSBuild aborts when the environment contains both HTTPS_PROXY and https_proxy.
$proxyNames = @("no_proxy", "NO_PROXY", "http_proxy", "HTTP_PROXY", "https_proxy", "HTTPS_PROXY",
                "all_proxy", "ALL_PROXY")
foreach ($name in $proxyNames) {
    Remove-Item "Env:$name" -ErrorAction SilentlyContinue
}

if (-not $NoBuild) {
    Write-Host "building msgui_smoke ($Configuration)..."
    & cmake --build $BuildDir --config $Configuration --target msgui_smoke
    if ($LASTEXITCODE -ne 0) {
        Write-Error "build failed with exit code $LASTEXITCODE"
        exit $LASTEXITCODE
    }
}

if (-not (Test-Path $smoke)) {
    Write-Error "smoke harness not found: $smoke"
    exit 1
}
# Absolute paths: the harness runs from its own directory, so relative ones break.
$smoke = (Resolve-Path -LiteralPath $smoke).Path
if ($Screenshot -and -not [System.IO.Path]::IsPathRooted($Screenshot)) {
    $Screenshot = Join-Path (Get-Location).Path $Screenshot
}
if ($Db -and -not [System.IO.Path]::IsPathRooted($Db)) {
    $Db = Join-Path (Get-Location).Path $Db
}

$arguments = @()
if ($Db) { $arguments += @("--db", $Db) }
if ($WaitReady) { $arguments += "--wait-ready" }
if ($OpenFirst) { $arguments += "--open-first" }
if ($OpenIndex -ge 0) { $arguments += @("--open-index", "$OpenIndex") }
if ($Search) { $arguments += @("--search", $Search) }
if ($Contacts) { $arguments += "--contacts" }
if ($ContactIndex -ge 0) { $arguments += @("--contact-index", "$ContactIndex") }
if ($Person) { $arguments += @("--person", $Person) }
if ($Screenshot) { $arguments += @("--screenshot", $Screenshot) }
if ($SelfTest -or $arguments.Count -eq 0) { $arguments += "--self-test" }

if ($Screenshot -and (Test-Path $Screenshot)) {
    Remove-Item $Screenshot -Force
}

Write-Host ("running: msgui_smoke " + ($arguments -join " "))
# msgui_smoke loads msgui.dll with LOAD_WITH_ALTERED_SEARCH_PATH, so it must run
# from the output directory even when the caller passes absolute arguments.
Push-Location (Split-Path -Parent $smoke)
try {
    & $smoke @arguments
    $code = $LASTEXITCODE
} finally {
    Pop-Location
}

if ($Screenshot) {
    if (Test-Path $Screenshot) {
        $size = (Get-Item $Screenshot).Length
        Write-Host "screenshot: $Screenshot ($size bytes)"
    } else {
        Write-Error "screenshot was not written: $Screenshot"
        exit 1
    }
}

exit $code
