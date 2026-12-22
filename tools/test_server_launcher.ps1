# test_server_launcher.ps1 - runs server_launcher.bat with typed answers in an empty folder, no game needed.
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_server_launcher.ps1   (exit code 0 = all passed)

$ErrorActionPreference = 'Stop'
$failed = 0
function Check([string]$name, [bool]$ok) {
    if ($ok) { Write-Host "ok   $name" } else { Write-Host "FAIL $name" -ForegroundColor Red; $script:failed++ }
}

$repo = Split-Path -Parent $PSScriptRoot

# Runs the launcher in a new folder with one answer per line and returns that folder.
function Invoke-Launcher([string[]]$answers) {
    $dir = Join-Path ([IO.Path]::GetTempPath()) ("launcher_test_" + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $dir | Out-Null
    Copy-Item -LiteralPath (Join-Path $repo 'server_launcher.bat') -Destination $dir
    $answerFile = Join-Path $dir 'answers.txt'
    [IO.File]::WriteAllText($answerFile, (($answers + '') -join "`r`n"))
    cmd /c "`"$(Join-Path $dir 'server_launcher.bat')`" < `"$answerFile`"" | Out-Null
    $dir
}

# buff off, both teams veteran, boss vanilla, speed off, default upload, manual start, then rendering
$defaults = @('2', '', '', '1', '2', '', '')
$dirs = @()
try {
    # Given the host keeps rendering on
    $dir = Invoke-Launcher ($defaults + '1'); $dirs += $dir
    $config = Get-Content -Raw -LiteralPath (Join-Path $dir 'server.json') | ConvertFrom-Json
    $launchArgs = Get-Content -Raw -LiteralPath (Join-Path $dir 'server_args.txt')

    # Then the server starts in a small window, so it cannot take the screen from the client
    Check 'server starts windowed at 640x360' ($launchArgs -match '(^|\s)-windowed\s+-ResX=640\s+-ResY=360(\s|$)')
    # And the DLL hides that window
    Check 'server.json turns hide_window on' ($config.hide_window -eq $true)
    Check 'rendering stays on' ($launchArgs -notmatch '-nullrhi')

    # Given the host turns rendering off
    $dir = Invoke-Launcher ($defaults + '2'); $dirs += $dir
    $launchArgs = Get-Content -Raw -LiteralPath (Join-Path $dir 'server_args.txt')

    # Then the server still starts windowed, as the game opens a window even with -nullrhi
    Check 'headless start adds -nullrhi' ($launchArgs -match '-nullrhi')
    Check 'headless start is windowed too' ($launchArgs -match '-windowed\s+-ResX=640\s+-ResY=360')
}
finally {
    foreach ($d in $dirs) { Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue }
}

if ($failed) { Write-Host "$failed failed" -ForegroundColor Red; exit 1 }
Write-Host 'all passed'
exit 0   # the launcher's own exit code (1, no game in the test folder) must not become this script's
