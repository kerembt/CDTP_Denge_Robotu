@echo off
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '%~dp0bluetooth_test.ps1'  *>&1 | Tee-Object -FilePath '%~dp0son_bluetooth_testi.log'"
pause
