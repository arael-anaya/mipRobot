# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Commits and pushes ONLY the test outputs:
# data/, figures/, results/. Source files are left for Ari to commit.
#
#   powershell -ExecutionPolicy Bypass -File ai_generated/tools/push_data.ps1
#   powershell -ExecutionPolicy Bypass -File ai_generated/tools/push_data.ps1 -Message "push tests"
# ============================================================================
param([string]$Message = "")

$root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Set-Location $root

$paths = @("data", "figures", "results") | Where-Object { Test-Path $_ }
if ($paths.Count -eq 0) { Write-Host "Nothing to push: no data, figures or results folder yet."; exit 0 }

git add -- $paths
$staged = git diff --cached --name-only -- $paths
if (-not $staged) { Write-Host "No new or changed test files."; exit 0 }

if (-not $Message) { $Message = "Test data and figures " + (Get-Date -Format "yyyy-MM-dd HH:mm") }
# Commit only these paths, even if other files are staged.
git commit -m $Message -- $paths
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
git push
