@echo off
rem Bluetooth ile kablosuz yukleme. Robot acik ve durmus olmali, Arduino IDE seri ekrani kapali olmali. Portu kendisi bulur.
powershell -NoProfile -ExecutionPolicy Bypass -Command "$k = Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match '^BTHENUM.*00001101.*9454C5D0' } | Select-Object -First 1; if ($k.Name -match 'COM\d+') { & '%~dp0robot_guncelle.ps1' -Port $Matches[0] *>&1 | Tee-Object -FilePath '%~dp0son_guncelleme.log' } else { 'Robotun Bluetooth portu bulunamadi, once denge_43 ile esles.' }"
pause
