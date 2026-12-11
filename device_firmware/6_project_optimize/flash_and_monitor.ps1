# Script nạp firmware và mở Serial Monitor cho 6_project_optimize
$env:IDF_PATH = "C:\Espressif\frameworks\esp-idf-v5.4.2"
& "C:\Espressif\frameworks\esp-idf-v5.4.2\export.ps1"

# Tự động tìm cổng COM của ESP32-C3
$ports = [System.IO.Ports.SerialPort]::GetPortNames() | Where-Object { $_ -ne "COM10" -and $_ -ne "COM11" }
if ($ports.Count -eq 0) {
    Write-Host "Không tìm thấy cổng COM của kit ESP32-C3. Vui lòng cắm cáp USB vào máy tính!" -ForegroundColor Yellow
    $port = Read-Host "Hoặc nhập tên cổng COM thủ công (ví dụ COM3, COM4)"
} else {
    $port = $ports[0]
    Write-Host "Đã phát hiện cổng COM: $port" -ForegroundColor Green
}

if ($port) {
    Set-Location "C:\He Thong Nhung\book-esp32c3-iot-projects-main\book-esp32c3-iot-projects-main\device_firmware\6_project_optimize"
    idf.py -p $port -b 460800 flash monitor
}
