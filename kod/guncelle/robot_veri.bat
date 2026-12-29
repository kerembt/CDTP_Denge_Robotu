@echo off
title Robot verisi (Bluetooth)
rem Robota COM portu olmadan, dogrudan Bluetooth ile baglanir. Cikti: son_veri.log
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0robot_veri.ps1"
pause
