@echo off
rem Crea tu VPK y tus datos de Trash TV a partir de TU copia. Opcional: arrastra la carpeta del juego encima.
where pwsh >nul 2>nul || (echo Falta PowerShell 7: instalalo desde Microsoft Store o con "winget install Microsoft.PowerShell". & pause & exit /b 1)
pwsh -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\convertir.ps1" %*
pause
