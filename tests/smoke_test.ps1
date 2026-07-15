# StorageSphere Phase 2 — End-to-End Smoke Test
# Run from the project root: powershell -ExecutionPolicy Bypass -File .\tests\smoke_test.ps1

Write-Host "Running StorageSphere Phase 2 E2E interactive smoke test via Python..." -ForegroundColor Cyan

python .\tests\smoke_test.py
exit $LASTEXITCODE
