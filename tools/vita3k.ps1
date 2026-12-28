# Instala un VPK en el Vita3K de ESTE proyecto (work\vita3k), lo lanza, espera y lo cierra. Las imagenes se sacan con "fotos" en prueba.txt.
# Uso: pwsh tools\vita3k.ps1 [-Segundos 40] [-Prueba archivo] [-Dejar]
param([int]$Segundos = 40, [string]$Prueba = '', [string]$Hasta = '', [switch]$Dejar, [string]$Vpk = 'build\vita\trashtv_pruebas.vpk')
$ErrorActionPreference = 'Stop'
$id = if ($Vpk -like '*pruebas*') { 'TRTV00002' } else { 'TRTV00001' }
$r = Split-Path $PSScriptRoot; $v = "$r\work\vita3k"; $app = "$v\fs\ux0\app\$id"; $dat = "$v\fs\ux0\data\trashtv"
New-Item -ItemType Directory -Force $app, $dat | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory("$r\$Vpk", $app, $true)
$pak = Get-Item "$r\build\datos.pak"; $ya = Get-Item "$dat\datos.pak" -ErrorAction SilentlyContinue
if (-not $ya -or $ya.Length -ne $pak.Length -or $ya.LastWriteTime -lt $pak.LastWriteTime) { Copy-Item $pak "$dat\datos.pak" }
if (Test-Path "$dat\registro.txt") { Move-Item -Force "$dat\registro.txt" "$dat\registro.anterior.txt" }
Remove-Item "$dat\fotos\*.png" -ErrorAction SilentlyContinue
if ($Prueba) { Copy-Item $Prueba "$dat\prueba.txt" } else { Remove-Item "$dat\prueba.txt" -ErrorAction SilentlyContinue }
$p = Start-Process "$v\emu\Vita3K.exe" -ArgumentList '--frontend', 'sdl', '-c', "`"$v\config.yml`"", '-r', $id -WorkingDirectory "$v\emu" -PassThru -RedirectStandardOutput "$v\salida.log" -RedirectStandardError "$v\error.log"
for ($i = 0; $i -lt $Segundos -and -not $p.HasExited; $i++) { Start-Sleep 1; if ($Hasta -and (Test-Path "$dat\$Hasta")) { Start-Sleep 1; break } }
if ($p.HasExited) { "SE CERRO SOLO (codigo $($p.ExitCode))" } elseif ($Dejar) { "sigue abierto, PID $($p.Id)" } else { Stop-Process -Id $p.Id }
if (Test-Path "$dat\registro.txt") { Get-Content "$dat\registro.txt" } else { 'SIN REGISTRO' }
