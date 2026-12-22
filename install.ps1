# CNTNT installer for Windows (World Is Bond)
# Run in PowerShell:  irm https://raw.githubusercontent.com/armyzennbeats-sys/cntnt/main/install.ps1 | iex
# Downloads the latest CNTNT-Windows-Setup.exe and runs it (VST3 for your DAW + the CNTNT app).
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$setup = Join-Path $env:TEMP 'CNTNT-Windows-Setup.exe'
Write-Host "Downloading CNTNT..."
Invoke-WebRequest -UseBasicParsing 'https://github.com/armyzennbeats-sys/cntnt/releases/latest/download/CNTNT-Windows-Setup.exe' -OutFile $setup
Unblock-File $setup
Write-Host "Installing (Windows will ask to allow it)..."
Start-Process -FilePath $setup -ArgumentList '/SILENT', '/NORESTART' -Verb RunAs -Wait
Remove-Item $setup -ErrorAction SilentlyContinue
Write-Host ""
Write-Host "CNTNT installed: the VST3 is in C:\Program Files\Common Files\VST3, the app is in the Start menu." -ForegroundColor Yellow
Write-Host "In Cubase: Studio > VST Plug-in Manager > Rescan (or just restart Cubase)."
