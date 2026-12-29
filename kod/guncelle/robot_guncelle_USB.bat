@echo off
rem USB kablosuyla yukleme (en saglam yol). Kartin portunu kendisi bulur. Cikti son_guncelleme.log dosyasina da yazilir.
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0robot_guncelle_USB.ps1' *>&1 | Tee-Object -FilePath '%~dp0son_guncelleme.log'"
pause
