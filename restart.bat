@echo off
title CTSimulation 一键重启
echo 正在清理旧进程...
taskkill /F /IM ctsim_backend.exe >nul 2>nul
timeout /t 2 /nobreak >nul
echo 正在启动后端...
start "CTSimulation" ctsim_backend.exe
timeout /t 3 /nobreak >nul
echo.
echo 后端已启动！
echo 打开浏览器访问: http://localhost:9001/
echo 测试数据: test_sender.exe 127.0.0.1 9500 10
echo.
pause
