# Empacota o TacticalGPS e instala como mod local no jogo.
# Uso: clique com o botao direito -> Executar com PowerShell
$ErrorActionPreference = 'Stop'

$wbExe      = 'E:\SteamLibrary\steamapps\common\Arma Reforger Experimental Tools\Workbench\ArmaReforgerWorkbenchSteamDiag.exe'
$proj       = 'D:\c0de\ArmaReforgeScriptGPS\addon.gproj'
$gameAddons = 'E:\SteamLibrary\steamapps\common\Arma Reforger\addons'
$publish    = 'D:\c0de\ArmaReforgeScriptGPS\publish'
$dest       = "$([Environment]::GetFolderPath('MyDocuments'))\My Games\ArmaReforger\addons\TacticalGPS"

if (Test-Path $publish) { Remove-Item $publish -Recurse -Force }
New-Item -ItemType Directory -Path $publish -Force | Out-Null

$argLine = '-gproj "' + $proj + '" -addonsDir "' + $gameAddons + '" -wbModule=ResourceManager -packAddon -packAddonDir "' + $publish + '"'
$p = Start-Process -FilePath $wbExe -ArgumentList $argLine -WorkingDirectory (Split-Path $proj) -PassThru -Wait -WindowStyle Hidden
if ($p.ExitCode -ne 0) { throw "packAddon falhou (exit $($p.ExitCode)). Veja o ultimo console.log do Workbench." }

if (!(Test-Path "$publish\data.pak")) { throw 'data.pak nao foi gerado.' }

if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
New-Item -ItemType Directory -Path $dest -Force | Out-Null
Copy-Item "$publish\addon.gproj" "$dest\addon.gproj"
Copy-Item "$publish\data.pak" "$dest\data.pak"
Copy-Item "$publish\resourceDatabase.rdb" "$dest\resourceDatabase.rdb"

Write-Host "Mod instalado em: $dest"
Get-ChildItem $dest -File | Select-Object Name, Length
