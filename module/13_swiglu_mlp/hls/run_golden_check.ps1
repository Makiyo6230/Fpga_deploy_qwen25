# =====================================================================
# Module 13 SwiGLU MLP - local golden check (PowerShell)
# Compiles src + tb with g++ and runs the stage-by-stage comparison
# against the golden .bin in data/. No Vitis HLS needed.
#
# Usage from the repository root:
#   powershell -ExecutionPolicy Bypass -File module/13_swiglu_mlp/hls/run_golden_check.ps1
# =====================================================================
$ErrorActionPreference = "Stop"

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $here

if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) {
    Write-Host "[ERROR] g++ not found. Make sure C:\mingw64\bin is on PATH." -ForegroundColor Red
    exit 1
}

New-Item -ItemType Directory -Force -Path build | Out-Null

Write-Host "==> compiling ..." -ForegroundColor Cyan
g++ -O2 -std=c++11 -Isrc -DDUMP_INTERMEDIATE src/swiglu_mlp.cpp tb/swiglu_mlp_tb.cpp -o build/tb_golden.exe
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] compile failed" -ForegroundColor Red
    exit 1
}

Write-Host "==> running check ..." -ForegroundColor Cyan
& ./build/tb_golden.exe
$rc = $LASTEXITCODE

Write-Host ""
if ($rc -eq 0) {
    Write-Host "RESULT: ALL STAGES PASS (exit code 0)" -ForegroundColor Green
} else {
    Write-Host "RESULT: SOME STAGE FAILED (exit code $rc)" -ForegroundColor Red
}
exit $rc
