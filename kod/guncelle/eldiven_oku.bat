@echo off
chcp 65001 >nul
echo Eldivenin karti okunuyor, 2-3 dakika surer. Karta bir sey yazilmaz. Pencereyi kapatma.
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0eldiven_oku.ps1' *>&1 | Tee-Object -FilePath '%~dp0son_eldiven.log'"
pause
