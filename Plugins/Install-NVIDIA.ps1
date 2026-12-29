# Puts NVIDIA's DLSS / Frame Generation / Reflex plugins into this project.
#
#   powershell -ExecutionPolicy Bypass -File Plugins\Install-NVIDIA.ps1 -Zip <the zip from https://developer.nvidia.com/rtx/dlss>
#
# The plugins belong to NVIDIA (NVIDIA RTX SDKs License): they may be shipped inside the packaged game, but not in a public
# repository. That is why Plugins/NVIDIA is not under version control. Without the folder the game still builds and simply has no DLSS.
param([Parameter(Mandatory = $true)][string]$Zip)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$Dest = Join-Path $PSScriptRoot 'NVIDIA'
if (Test-Path $Dest) { throw "$Dest already exists. Move it away first." }
$Want = 'DLSS', 'StreamlineCore', 'StreamlineDLSSG', 'StreamlineReflex', 'StreamlineNGXCommon'
# NVIDIA's ready-made binaries only fit the exact engine build they were made for: leave them out, Unreal builds the source instead.
$Skip = '^Plugins/[^/]+/(Binaries/Win(64|Arm64)/|Binaries/ThirdParty/WinArm64/|Intermediate/|Docs/)|\.pdb$'
$Archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path $Zip))
try {
    $Files = 0
    foreach ($E in $Archive.Entries) {
        $N = $E.FullName.Replace('\', '/')
        if ($N.EndsWith('/') -or $N -notmatch '^Plugins/([^/]+)/' -or $Want -notcontains $Matches[1] -or $N -match $Skip) { continue }
        $T = [IO.Path]::GetFullPath((Join-Path $Dest $N.Substring(8)))
        if (-not $T.StartsWith($Dest + '\')) { throw "Unexpected path in the zip: $N" }
        [void](New-Item -ItemType Directory -Force (Split-Path $T))
        [IO.Compression.ZipFileExtensions]::ExtractToFile($E, $T, $true)
        $Files++
    }
}
finally { $Archive.Dispose() }
foreach ($W in $Want) {
    $U = Join-Path $Dest "$W\$W.uplugin"
    if (-not (Test-Path $U)) { throw "$W is missing in this zip." }
    # "Installed" tells Unreal to expect ready-made binaries
    [IO.File]::WriteAllText($U, ([IO.File]::ReadAllText($U) -replace '(?m)^\s*"Installed"\s*:\s*true\s*,\s*\r?\n', ''))
}
"$Files files installed in $Dest"
