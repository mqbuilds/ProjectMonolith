# test_package.ps1 - checks tools\package.ps1 with stand-in DLLs, no build needed.
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_package.ps1   (exit code 0 = all passed)

$ErrorActionPreference = 'Stop'
$failed = 0
function Check([string]$name, [bool]$ok) {
    if ($ok) { Write-Host "ok   $name" } else { Write-Host "FAIL $name" -ForegroundColor Red; $script:failed++ }
}

$repo = Split-Path -Parent $PSScriptRoot
# .NET directly, not Get-FileHash: Windows PowerShell can miss that module when started from another shell.
function Get-Sha256([string]$path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($path)
    try { [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '').ToLowerInvariant() } finally { $stream.Dispose() }
}
$tmp  = Join-Path ([IO.Path]::GetTempPath()) ("pkg_test_" + [Guid]::NewGuid().ToString('N'))
try {
    # Given a repository copy whose build produced the three DLLs
    New-Item -ItemType Directory -Path (Join-Path $tmp 'x64\v45') | Out-Null
    foreach ($f in 'server_launcher.bat', 'client_launcher.bat', 'deckbuilder.bat', 'rematch.bat',
                   'LICENSE.txt', 'NOTICE.md', 'THIRD_PARTY_LICENSES.md', 'HOW_TO_PLAY.md') {
        Copy-Item -LiteralPath (Join-Path $repo $f) -Destination $tmp
    }
    foreach ($dll in 'Server.dll', 'Client.dll', 'DXGI.dll') {
        [IO.File]::WriteAllText((Join-Path $tmp "x64\v45\$dll"), "stand-in $dll")
    }

    # When it is packaged as v9.8.7 from commit abc123
    & (Join-Path $PSScriptRoot 'package.ps1') -Root $tmp -Version 'v9.8.7' -Commit 'abc123' | Out-Null
    $dist = Join-Path $tmp 'dist'
    $zip  = Join-Path $dist 'ProjectMonolith-v9.8.7.zip'

    # Then the zip holds exactly what a player installs, flat
    Check 'zip exists' (Test-Path -LiteralPath $zip)
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $z = [IO.Compression.ZipFile]::OpenRead($zip)
    $names = @($z.Entries | ForEach-Object FullName | Sort-Object)
    $z.Dispose()
    $want = @('Client.dll', 'DXGI.dll', 'HOW_TO_PLAY.md', 'LICENSE.txt', 'NOTICE.md', 'Server.dll',
              'THIRD_PARTY_LICENSES.md', 'client_launcher.bat', 'deckbuilder.bat', 'rematch.bat',
              'server_launcher.bat') | Sort-Object
    Check 'zip holds the DLLs, scripts and license files, nothing else' ((Compare-Object $names $want) -eq $null)

    # And SHA256SUMS.txt lists the zip and every DLL with the hashes a player gets from Get-FileHash
    $sums = Get-Content -LiteralPath (Join-Path $dist 'SHA256SUMS.txt')
    $zipHash = Get-Sha256 $zip
    Check 'SHA256SUMS lists the zip' ($sums -contains "$zipHash  ProjectMonolith-v9.8.7.zip")
    foreach ($dll in 'Server.dll', 'Client.dll', 'DXGI.dll') {
        $h = Get-Sha256 (Join-Path $tmp "x64\v45\$dll")
        Check "SHA256SUMS lists $dll" ($sums -contains "$h  $dll")
    }

    # And the release notes name the commit and repeat the checksums
    $notes = Get-Content -Raw -LiteralPath (Join-Path $dist 'RELEASE_NOTES.md')
    Check 'notes name the commit' ($notes -match 'abc123')
    Check 'notes include the zip checksum' ($notes -match $zipHash)

    # Given a DLL is missing, then packaging fails
    Remove-Item -LiteralPath (Join-Path $tmp 'x64\v45\DXGI.dll')
    $threw = $false
    try { & (Join-Path $PSScriptRoot 'package.ps1') -Root $tmp -Version 'v9.8.7' -Commit 'abc123' | Out-Null } catch { $threw = $true }
    Check 'a missing DLL stops the packaging' $threw
}
finally {
    if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
}
if ($failed) { Write-Host "$failed failed" -ForegroundColor Red; exit 1 }
Write-Host "all passed"
