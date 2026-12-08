@echo off
rem Kerem robotu: Bluetooth portu COM8. Cikti son_guncelleme.log dosyasina da yazilir.
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0robot_guncelle.ps1' -Port COM8 *>&1 | Tee-Object -FilePath '%~dp0son_guncelleme.log'"
pause
