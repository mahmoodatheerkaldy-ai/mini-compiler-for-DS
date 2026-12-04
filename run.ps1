# ============================================================================
# Mini Compiler - One-Command Build & Run
# ============================================================================
# Usage:
#   .\run.ps1              # compiles + runs built-in demo (reads input from stdin)
#   .\run.ps1 script.txt   # compiles + runs script.txt (reads input from stdin)
#
# Single command replaces:
#   g++ -std=c++17 -Wall -Wextra main.cpp -o mini_lang.exe
#   ./mini_lang.exe [script.txt]
# ============================================================================

param(
    [string]$Script = $null
)

$ErrorActionPreference = "Stop"

Write-Host "[Build] Compiling main.cpp ..." -ForegroundColor Cyan
g++ -std=c++17 -Wall -Wextra main.cpp -o mini_lang.exe

if ($LASTEXITCODE -ne 0) {
    Write-Host "[Build] Compilation failed." -ForegroundColor Red
    exit 1
}

Write-Host "[Build] OK. Running..." -ForegroundColor Cyan
Write-Host ""

if ($Script) {
    & ./mini_lang.exe $Script
} else {
    & ./mini_lang.exe
}
