$ErrorActionPreference = 'Continue'
. 'C:\Espressif\tools\Microsoft.v5.5.5.PowerShell_profile.ps1'
$cmd = "idf.py -p COM4 monitor > `"C:\ESP32\cloud-frame-firmware\monitor.log`" 2>&1"
# 后台启动 monitor，主脚本等待 25 秒后由调用方终止
Invoke-Expression $cmd
