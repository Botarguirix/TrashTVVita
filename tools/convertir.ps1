# Saca de TU copia de Trash TV el VPK personal y datos.pak. No cambia nada en la carpeta del juego y no descarga nada.
# Uso: CONVERTIR.bat ["carpeta del juego"]. Sale todo en la carpeta "salida".
param([string]$Juego = "C:\Program Files (x86)\Steam\steamapps\common\Trash TV")
$ErrorActionPreference = 'Stop'; $raiz = Split-Path $PSScriptRoot; Set-Location $raiz
function Para($t) { Write-Host "`nNO SE PUEDE SEGUIR: $t" -ForegroundColor Red; exit 1 }

# 1. La version del juego (se comprueba por huella, no por nombre)
$huellas = [ordered]@{
    'TrashTV.exe'                   = '90c24c66f38ab97bbcfe89e0e5f9b980dca93588aaf7e52622391be55487ddc0'
    'Content\Audio\Wave Bank.xwb'   = '23acab17ce77dcd9bf34327e39c04693e08406ac8e95334a8c22cd4d7f81e06e'
    'Content\Audio\Sound Bank.xsb'  = '6df2e6e37a7f23c450bf077869454017b8fde8abe73988a7c12bcfb6f1469190'
    'Content\Audio\LawriesXACT.xgs' = '83832e506824af3c2fc26efc599b8bf26776b1c5d8edf861807549e408ab14fe'
}
if (-not (Test-Path (Join-Path $Juego 'TrashTV.exe'))) { Para "no encuentro TrashTV.exe en '$Juego'. Arrastra la carpeta del juego encima de CONVERTIR.bat." }
foreach ($a in $huellas.Keys) {
    $r = Join-Path $Juego $a
    if (-not (Test-Path $r) -or (Get-FileHash $r -Algorithm SHA256).Hash -ne $huellas[$a]) { Para "'$a' no es el de la version admitida: Steam 1.0.0.0 (build 534602)." }
}
Write-Host "Version del juego correcta: Steam 1.0.0.0 (build 534602)."

# 2. Herramientas del PC (ver README)
$bash = @("$env:ProgramFiles\Git\bin\bash.exe", "$env:LOCALAPPDATA\Programs\Git\bin\bash.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
$sdk = if ($env:VITASDK) { $env:VITASDK } else { 'C:\vitasdk' }
$faltan = @()
if (-not $bash) { $faltan += 'Git para Windows' }
if (-not (Test-Path 'C:\msys64\ucrt64\bin\g++.exe')) { $faltan += 'MSYS2 con g++ (ucrt64)' }
if (-not (Test-Path "$sdk\share\vita.toolchain.cmake")) { $faltan += 'VitaSDK con vitaGL' }
foreach ($h in 'python', 'cmake', 'ninja') { if (-not (Get-Command $h -ErrorAction SilentlyContinue) -and -not (Test-Path "C:\msys64\ucrt64\bin\$h.exe")) { $faltan += $h } }
if ($faltan) { Para "faltan herramientas: $($faltan -join ', ')." }

# 3. Traducir, compilar y convertir
$env:TRASHTV = $Juego; $env:VITASDK = $sdk -replace '\\', '/'
& $bash tools/compila.sh personal; if ($LASTEXITCODE) { Para 'ha fallado la compilacion (mira las lineas de arriba).' }
New-Item -ItemType Directory -Force salida | Out-Null
Write-Host "Convirtiendo los datos del juego (tarda unos minutos)..."
& build\pc\convierte.exe $Juego salida\datos.pak; if ($LASTEXITCODE) { Para 'ha fallado la conversion de los datos.' }
Copy-Item build\vita\trashtv.vpk salida\ -Force

# 4. Instrucciones y zip personal
$atajos = if (Test-Path work\atajos\efectos_rapidos.cpp) { 'CON atajos de dibujo (rapido)' } else { 'SIN atajos de dibujo: ira claramente mas lento que lo medido' }
@"
Trash TV para PS Vita - TUS archivos personales. No los compartas.
Este VPK va $atajos.

1. Copia datos.pak a ux0:data/trashtv/datos.pak
2. Instala trashtv.vpk con VitaShell.
Hace falta una Vita con HENkaku/Ensō y libshacccg.suprx. El juego pide 444/222 MHz al arrancar (gasta mas bateria).
"@ | Set-Content salida\LEEME.txt
Compress-Archive -Path salida\trashtv.vpk, salida\datos.pak, salida\LEEME.txt -DestinationPath salida\TrashTV_personal.zip -Force
Write-Host "`nListo. Todo esta en la carpeta 'salida'. El VPK va $atajos." -ForegroundColor Green
