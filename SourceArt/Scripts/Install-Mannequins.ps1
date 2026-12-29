# Copies Epic's template characters and their animations from your own Unreal Engine 5.9 into this project.
#
#   powershell -ExecutionPolicy Bypass -File SourceArt\Scripts\Install-Mannequins.ps1 [-Engine <folder of UE_5.9>]
#
# They belong to Epic Games and come with every Unreal installation (template content), but may not be published as editable files.
# That is why Content/Characters/Mannequins is not under version control. The game does not work without them: everybody walks with these animations.
param([string]$Engine = '')
$ErrorActionPreference = 'Stop'
if (-not $Engine) { $Engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $Engine) { $Engine = (Get-ItemProperty 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.9' }
$List = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
if (-not $Engine -and (Test-Path $List)) { $Engine = ((Get-Content $List -Raw | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' } | Select-Object -First 1).InstallLocation }
if (-not $Engine) { throw 'Unreal Engine 5.9 was not found. Add -Engine "<folder of UE_5.9>".' }
$From = Join-Path $Engine 'Templates\TemplateResources\High\Characters\Content\Mannequins'
if (-not (Test-Path $From)) { throw "$From does not exist. In the Epic Games Launcher, open the options of Unreal Engine 5.9 and add 'Templates and Feature Packs'." }
$To = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\Content\Characters\Mannequins'))
if (Test-Path $To) { throw "$To already exists." }
Copy-Item $From $To -Recurse
"{0} files copied to {1}" -f (Get-ChildItem $To -Recurse -File).Count, $To
