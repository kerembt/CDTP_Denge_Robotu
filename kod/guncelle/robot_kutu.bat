@echo off
rem Robotun kara kutusunu (durmadan onceki 40 s, son 4 kayit) USB'den okur
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0robot_kutu.ps1"
pause
