$ErrorActionPreference = 'Continue'
$py = 'C:\Espressif\tools\python\v5.5.5\venv\Scripts\python.exe'
$code = @'
import serial, time, sys
p = 'COM4'
try:
    s = serial.Serial(p, 115200, timeout=2)
except Exception as e:
    print('OPEN FAILED:', e); sys.exit(0)
s.reset_input_buffer()
time.sleep(0.5)
deadline = time.time() + 20
buf = b''
while time.time() < deadline:
    chunk = s.read(4096)
    if chunk:
        buf += chunk
s.close()
open(r'C:\ESP32\cloud-frame-firmware\runtime.log','wb').write(buf)
print('READ BYTES:', len(buf))
'@
$code | & $py -
