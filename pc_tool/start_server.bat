@echo off
chcp 65001 >nul
cd /d "%~dp0"

where py >nul 2>nul
if %errorlevel%==0 (
  start "LightRecorder Serial Server" /min py -m http.server 8000
  timeout /t 1 >nul
  start "" http://localhost:8000/serial_plot.html
  exit /b 0
)

where python >nul 2>nul
if %errorlevel%==0 (
  start "LightRecorder Serial Server" /min python -m http.server 8000
  timeout /t 1 >nul
  start "" http://localhost:8000/serial_plot.html
  exit /b 0
)

echo.
echo 未找到 Python。请直接双击 serial_plot.html 用 Chrome/Edge 打开；
echo 如果浏览器提示 Web Serial 不可用，请安装 Python 3 后重试本脚本。
echo.
pause
