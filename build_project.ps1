$ErrorActionPreference = 'Continue'
. 'C:\Espressif\tools\Microsoft.v5.5.5.PowerShell_profile.ps1'
Set-Location 'C:\ESP32\cloud-frame-firmware'
$env:CCACHE_DISABLE = "1"
$log = 'C:\ESP32\cloud-frame-firmware\build.log'

# 用 shell 层重定向到文件，避免 *>&1 | Out-File 管道导致 gcc/cc1 阻塞
$cmd = "idf.py build > `"$log`" 2>&1"
Invoke-Expression $cmd
$code = $LASTEXITCODE
"build exit: $code" | Out-File -FilePath $log -Append -Encoding utf8
Write-Output "BUILD_EXIT=$code"
