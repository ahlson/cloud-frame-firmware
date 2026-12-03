$ErrorActionPreference = 'Continue'
. 'C:\Espressif\tools\Microsoft.v5.5.5.PowerShell_profile.ps1'
Set-Location 'C:\ESP32\cloud-frame-firmware'
$env:CCACHE_DISABLE = "1"

# 烧录到 COM4（CH343 UART 下载口），仅写入本项目分区，不擦除整片 Flash
$cmd = "idf.py -p COM4 flash monitor > `"C:\ESP32\cloud-frame-firmware\flash.log`" 2>&1"
Invoke-Expression $cmd
Write-Output "FLASH_DONE"
