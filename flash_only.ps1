$ErrorActionPreference = 'Continue'
. 'C:\Espressif\tools\Microsoft.v5.5.5.PowerShell_profile.ps1'
Set-Location 'C:\ESP32\cloud-frame-firmware'
$env:CCACHE_DISABLE = "1"
$cmd = "idf.py -p COM4 flash > `"C:\ESP32\cloud-frame-firmware\flash_only.log`" 2>&1"
Invoke-Expression $cmd
Write-Output "FLASH_EXIT=$LASTEXITCODE"
