# package.ps1 - packs a finished build into a release: dist\ProjectMonolith-<version>.zip,
# dist\SHA256SUMS.txt and dist\RELEASE_NOTES.md. The release workflow runs it after build.ps1.
#
#   -Version <tag>  : release name, e.g. v1.0.0
#   -Commit <sha>   : the commit the build was made from; named in the notes
#   -Root <folder>  : repository root (default: the folder above tools\)
#   -Repo <o/r>     : GitHub repository named in the notes (default: the one the workflow runs in)

param(
    [Parameter(Mandatory)] [string]$Version,
    [Parameter(Mandatory)] [string]$Commit,
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [string]$Repo = $(if ($env:GITHUB_REPOSITORY) { $env:GITHUB_REPOSITORY } else { 'mqbuilds/ProjectMonolith' })
)

$ErrorActionPreference = 'Stop'

$Dlls  = @('Server.dll', 'Client.dll', 'DXGI.dll')
$Files = @('server_launcher.bat', 'client_launcher.bat', 'deckbuilder.bat', 'rematch.bat',
           'HOW_TO_PLAY.md', 'LICENSE.txt', 'NOTICE.md', 'THIRD_PARTY_LICENSES.md')

$build = Join-Path $Root 'x64\v45'
$dist  = Join-Path $Root 'dist'
$name  = "ProjectMonolith-$Version.zip"

$sources = @($Dlls | ForEach-Object { Join-Path $build $_ }) + @($Files | ForEach-Object { Join-Path $Root $_ })
$missing = @($sources | Where-Object { -not (Test-Path -LiteralPath $_ -PathType Leaf) })
if ($missing.Count) { throw ("Missing, nothing packaged: " + ($missing -join ', ')) }

if (Test-Path -LiteralPath $dist) { Remove-Item -LiteralPath $dist -Recurse -Force }
New-Item -ItemType Directory -Path $dist | Out-Null
$zip = Join-Path $dist $name
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($src in $sources) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $src, (Split-Path -Leaf $src), [IO.Compression.CompressionLevel]::Optimal)
    }
} finally { $archive.Dispose() }

# .NET directly, not Get-FileHash: Windows PowerShell can miss that module when started from another shell.
function Get-Sha256([string]$path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($path)
    try { [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '').ToLowerInvariant() } finally { $stream.Dispose() }
}

# Same format as sha256sum: "<hash>  <file>"
$sums = @("$(Get-Sha256 $zip)  $name") + @($Dlls | ForEach-Object { "$(Get-Sha256 (Join-Path $build $_))  $_" })
[IO.File]::WriteAllText((Join-Path $dist 'SHA256SUMS.txt'), (($sums -join "`n") + "`n"))

$notes = @"
## Install

Unzip into the game's ``OrionGame\Binaries\Win64`` folder, then follow HOW_TO_PLAY.md.

## Verify

Built by GitHub Actions from commit $Commit.

In PowerShell, ``Get-FileHash $name`` must match the first line:

``````
$($sums -join "`n")
``````

Build attestation: ``gh attestation verify $name -R $Repo``
"@
[IO.File]::WriteAllText((Join-Path $dist 'RELEASE_NOTES.md'), ($notes -replace "`r", '') + "`n")
Write-Host "Packaged $zip"
