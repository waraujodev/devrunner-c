@echo off
call "%~dp0gerar-portatil.bat" "%~1" instalador
exit /b %errorlevel%
