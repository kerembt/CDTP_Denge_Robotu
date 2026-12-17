@echo off
rem Kerem robotu: Bluetooth portu COM11 (17.12.2026). Cikti son_guncelleme.log dosyasina da yazilir.
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0robot_guncelle.ps1' -Port COM11 *>&1 | Tee-Object -FilePath '%~dp0son_guncelleme.log'"
pause
