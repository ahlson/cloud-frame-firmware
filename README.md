# ESP32-S3 云端电子相框固件

真实 ESP32-S3 N16R8 硬件固件，接入 VPS 云端管理系统。

## 硬件配置
- 芯片：ESP32-S3 QFN56 rev0.2，16MB Flash，8MB Octal PSRAM
- 下载口：COM4（CH343 USB-UART）
- 原生 USB：COM5（VID_303A，USB-OTG/JTAG，本版未使用）
- 屏幕：未连接（第一版用串口日志验证照片下载/校验/切换/播放状态）

## 网络
- Wi-Fi STA：Redmi_9E6E_5G（2.4G），静态 IP 192.168.2.230
- 云端：http://192.168.2.177:18080
- 协议：见 `C:\ESP32\remote-frame-test\docs\DEVICE-PROTOCOL.md`

## 功能
1. Wi-Fi STA 自动连接 + 断网重连
2. 设备注册（保存 token 到内存）
3. 每 15s 心跳（上报 RSSI / 空闲堆 / uptime / 当前照片 / 播放状态）
4. 每 5s 轮询指令
5. SET_PHOTO / NEXT / PREVIOUS / PAUSE / RESUME / SYNC_PLAYLIST
6. 照片下载 + SHA256 校验 + LittleFS 持久化
7. 指令执行结果上报（幂等）
8. 服务器不可用时自动重试并重注册

## 存储
- LittleFS 分区 label=`storage`，约 15MB（partitions.csv）
- 挂载点 `/spiffs`，照片按 `<sha256>.bin` 命名

## 编译与烧录
```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File build_project.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File flash_project.ps1
```

## 分区表
```
nvs      0x9000    24KB
phy_init 0xf000    4KB
factory  0x20000   6MB
storage  0x620000  ~15.8MB
```
