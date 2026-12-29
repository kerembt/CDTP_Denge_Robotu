@echo off
rem ayar_gonder.txt icindeki satirlari USB'den robota gonderir (yazilim yuklemez)
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0robot_ayar.ps1' *>&1 | Tee-Object -FilePath '%~dp0son_ayar.log'"
pause
