@echo off
chcp 65001 >nul
echo Eldivene robotun adresi yaziliyor. Robot acik olsun, pencereyi kapatma.
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0eldiven_esle.ps1' *>&1 | Tee-Object -FilePath '%~dp0son_eldiven.log'"
pause
