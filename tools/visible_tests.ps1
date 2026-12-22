# Every test and check, each part a row in the progress window: finds Python and calls tools/suite.py, which does the
# rest (docs/architecture/testing.md). Prints what the parts wrote; the exit code is the first one's that failed, or 0.
#   powershell -File tools/visible_tests.ps1 [-Build release|debug] [-Arguments "--times name ..."] [-Anyway]
param(
    [ValidateSet("release", "debug")] [string]$Build = "release",
    [string]$Arguments = "",
    [switch]$Anyway
)

# The user's Python, the one git's hooks run: MSYS2 has a Python of its own, first on PATH once its folder is put
# there, so it is skipped, with either slash (tools/tests_program.py writes /).
$python = Get-Command python -All -CommandType Application |
    Where-Object { $_.Source.Replace("/", "\") -notlike "C:\msys64\*" } |
    Select-Object -First 1 -ExpandProperty Source
if (-not $python) {
    Write-Host "Python was not found on PATH."
    exit 1
}
$words = @("--build", $Build, "--arguments=$Arguments")
if ($Anyway) {
    $words += "--anyway"
}
& $python -I (Join-Path $PSScriptRoot "suite.py") @words
exit $LASTEXITCODE
