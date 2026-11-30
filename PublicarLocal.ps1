# Empacota o TacticalGPS e instala como mod local no jogo.
# Uso: clique com o botao direito -> Executar com PowerShell
$ErrorActionPreference = 'Stop'

$wbExe      = 'E:\SteamLibrary\steamapps\common\Arma Reforger Experimental Tools\Workbench\ArmaReforgerWorkbenchSteamDiag.exe'
$proj       = 'D:\c0de\ArmaReforgeScriptGPS\addon.gproj'
$gameAddons = 'E:\SteamLibrary\steamapps\common\Arma Reforger\addons'
$publish    = 'D:\c0de\ArmaReforgeScriptGPS\publish'
$dest       = "$([Environment]::GetFolderPath('MyDocuments'))\My Games\ArmaReforger\addons\TacticalGPS"

# O Workbench empacota TUDO que esta na raiz do projeto. Como os fontes de
# referencia (afsd-scripts) ficam la para consulta, montamos um diretorio de
# build limpo com apenas o gproj e os scripts do mod.
$root       = 'D:\c0de\ArmaReforgeScriptGPS'
$buildSrc   = "$root\build-src"
if (Test-Path $buildSrc) { Remove-Item $buildSrc -Recurse -Force }
New-Item -ItemType Directory -Path "$buildSrc\Scripts\Game" -Force | Out-Null
Copy-Item "$root\addon.gproj" "$buildSrc\addon.gproj"
Copy-Item "$root\Scripts\Game\GPS" "$buildSrc\Scripts\Game\GPS" -Recurse
$buildProj  = "$buildSrc\addon.gproj"

if (Test-Path $publish) { Remove-Item $publish -Recurse -Force }
New-Item -ItemType Directory -Path $publish -Force | Out-Null

$argLine = '-gproj "' + $buildProj + '" -addonsDir "' + $gameAddons + '" -wbModule=ResourceManager -packAddon -packAddonDir "' + $publish + '"'
$p = Start-Process -FilePath $wbExe -ArgumentList $argLine -WorkingDirectory $buildSrc -PassThru -Wait -WindowStyle Hidden
if ($p.ExitCode -ne 0) { throw "packAddon falhou (exit $($p.ExitCode)). Veja o ultimo console.log do Workbench." }

if (!(Test-Path "$publish\data.pak")) { throw 'data.pak nao foi gerado.' }

if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
New-Item -ItemType Directory -Path $dest -Force | Out-Null
Copy-Item "$publish\addon.gproj" "$dest\addon.gproj"
Copy-Item "$publish\data.pak" "$dest\data.pak"
Copy-Item "$publish\resourceDatabase.rdb" "$dest\resourceDatabase.rdb"

Write-Host "Mod instalado em: $dest"
Get-ChildItem $dest -File | Select-Object Name, Length
