# Paquete publico: solo la herramienta, sacada de lo que esta en git (nunca work/, build/ ni nada del juego). No publica nada.
$ErrorActionPreference = 'Stop'; $raiz = Split-Path $PSScriptRoot; Set-Location $raiz
New-Item -ItemType Directory -Force build\publico | Out-Null
if (Test-Path work\atajos\humo.cpp) { python tools\candado.py comprueba; if ($LASTEXITCODE) { throw 'atajos.candado no esta al dia' } }
$z = 'build\publico\TrashTVVita-convertidor.zip'
git archive --format=zip -o $z HEAD CONVERTIR.bat CMakeLists.txt README.md LICENSE atajos.candado src tools third_party sce_sys
if ($LASTEXITCODE) { throw 'git archive ha fallado' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dentro = [IO.Compression.ZipFile]::OpenRead((Resolve-Path $z))
$mal = $dentro.Entries | Where-Object { $_.FullName -match '(^|/)(work|build|salida)/|\.(pak|vpk|xnb|xwb|xsb|xgs|lvl|oel|exe|dll|log)$' }
$n = $dentro.Entries.Count; $dentro.Dispose()
if ($mal) { Remove-Item $z; throw "El paquete llevaba algo privado: $($mal.FullName -join ', ')" }
"$z : $n archivos, $([math]::Round((Get-Item $z).Length / 1MB, 2)) MB"
