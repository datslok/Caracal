# Runs every test and check in a window of its own, so the run shows on the screen even when Claude starts it (its
# shell has no visible console): in a new window, builds and runs tests.exe, each drawing a progress bar, then the
# Python tests, the checks and the random programs (if needed); prints what they wrote and exits with their code. On a
# failure the window shows what failed and stays open until closed or 10 seconds pass (never forever: a run Claude
# started would hang).
#   powershell -File tools/visible_tests.ps1 [-Build release|debug] [-Arguments "--times name ..."] [-Anyway]
# A branch that changed only docs gets the docs check alone (tools/docs_only.py).
# -InWindow and -Log are this script's own, for the part that runs inside the window.
param(
    [ValidateSet("release", "debug")] [string]$Build = "release",
    [string]$Arguments = "",
    [switch]$InWindow,
    [switch]$Anyway,
    [string]$Log = ""
)

# The user's Python, the one git's hooks run: MSYS2 has a Python of its own, first on PATH once its folder is put
# there (and the window inherits that PATH), so it is skipped.
$python = Get-Command python -All -CommandType Application | Where-Object { $_.Source -notlike "C:\msys64\*" } |
    Select-Object -First 1 -ExpandProperty Source
if (-not $python) {
    Write-Host "Python was not found on PATH."
    exit 1
}
# Only ucrt64\bin: MSYS2's usr\bin holds a script named cmd that shadows Windows' own (docs/architecture/build.md).
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
# Below normal, so a call or a game in use keeps the CPU while the build and tests use every core; the window, ninja,
# the compilers and tests.exe started from here inherit it (Windows passes a below-normal class to child processes).
(Get-Process -Id $PID).PriorityClass = "BelowNormal"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$folder = Join-Path $root "build\$Build"

# How long the window stays open on a failure. No key closes it: the window takes the keyboard when it opens, so
# someone typing elsewhere would close it by accident. Its close button ends it early.
$failureSeconds = 10

# Appends a program's output to the log as plain text. A standard-error line comes as an error record, whose text is
# its message: "$_" of an empty one would print its type name.
function Add-ToLog {
    process {
        $line = if ($_ -is [Management.Automation.ErrorRecord]) { $_.Exception.Message } else { "$_" }
        $line | Out-File -FilePath $Log -Append -Encoding utf8
    }
}

if ($InWindow) {
    $host.UI.RawUI.WindowTitle = "Caracal tests"
    # Programs write UTF-8 (Python told so by -X utf8); each line goes to the log as plain text, as PowerShell 5.1's
    # own redirection would write UTF-16 and wrap every standard-error line in an error record.
    [Console]::OutputEncoding = [Text.Encoding]::UTF8
    $testArguments = @($Arguments -split " " | Where-Object { $_ -ne "" })
    Remove-Item $Log -ErrorAction SilentlyContinue
    # The build first, its bar drawn on this window as the tests' is (the user's choice, Dec 17 2026); its warnings and
    # errors go to the log. A failed one runs nothing after it.
    & $python -I -X utf8 tools/build_progress.py $folder 2>&1 | Add-ToLog
    $code = $LASTEXITCODE
    if ($code -eq 0) {
        & (Join-Path $folder "tests.exe") @testArguments 2>&1 | Add-ToLog
        $code = $LASTEXITCODE
        # The checks and the Python tests, after the C++ ones, so no more than 8 run at once. They run even after a
        # failure, so one log shows every one.
        & $python -I -X utf8 tools/run_checks.py 2>&1 | Add-ToLog
        if ($code -eq 0) {
            $code = $LASTEXITCODE
        }
        # Random programs against Python, unless only named tests were asked for. The script itself says when the
        # branch changed nothing that frees memory (the user's choice, Dec 13 2026; docs/architecture/testing.md).
        if ($testArguments.Count -eq 0) {
            "== tools/random_programs.py" | Out-File -FilePath $Log -Append -Encoding utf8
            & $python -I -X utf8 tools/random_programs.py --build $Build --when-needed 2>&1 | Add-ToLog
            if ($code -eq 0) {
                $code = $LASTEXITCODE
            }
        }
    }
    # Written before waiting: a window closed with its button reports its own exit code, not the tests'.
    Set-Content -Path "$Log.code" -Value $code
    if ($code -ne 0) {
        Get-Content $Log | Write-Host
        Write-Host ""
        Write-Host "Tests failed. Close this window, or it closes by itself in $failureSeconds s."
        Start-Sleep -Seconds $failureSeconds
    }
    exit $code
}

# On a main level with GitHub and unchanged, a run tests nothing new: mostly one sent beside a commit that was refused
# (the user's choice, Dec 17 2026, a mistake at 6). -Anyway runs it, as to watch a run on purpose.
if (-not $Anyway) {
    & $python -I -B -X utf8 tools/docs_only.py --nothing-new
    if ($LASTEXITCODE -eq 0) {
        Write-Host "main is as on GitHub and unchanged: nothing new to test. To run anyway, add -Anyway."
        exit 1
    }
}

# Only docs changed on this branch: no test reads them, so the docs check alone says enough (the user's choice,
# Dec 12 2026). Tests asked for by -Arguments run whatever changed.
if ($Arguments -eq "") {
    & $python -I -B -X utf8 tools/docs_only.py
    if ($LASTEXITCODE -eq 0) {
        Write-Host "Only docs changed: the docs check alone, no build and no tests."
        & $python -I -B -X utf8 tools/docs_check.py
        $code = $LASTEXITCODE
        if ($code -eq 0) {
            Write-Host "The docs check passed."
        }
        exit $code
    }
}

# A fresh clone has no build folder yet: configure it from its preset first.
if (-not (Test-Path (Join-Path $folder "build.ninja"))) {
    cmake --preset $Build
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}
# Start-Process joins its arguments with spaces, so each value is quoted.
$log = Join-Path $env:TEMP "caracal_tests.log"
$windowArguments = @("-NoProfile", "-File", ('"{0}"' -f $PSCommandPath), "-InWindow", "-Build", $Build,
    "-Log", ('"{0}"' -f $log), "-Arguments", ('"{0}"' -f $Arguments))
Remove-Item "$log.code" -ErrorAction SilentlyContinue
Start-Process powershell -ArgumentList $windowArguments -Wait
Get-Content $log
# No code file: the window was closed before the tests finished.
if (-not (Test-Path "$log.code")) {
    Write-Host "The test window was closed before the tests finished."
    exit 1
}
exit [int](Get-Content "$log.code")
