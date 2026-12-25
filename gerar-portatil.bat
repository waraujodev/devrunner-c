@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "versao="
set /p "versao="<versao.txt
set "nova=%~1"
if not defined nova (
    echo Versao atual: %versao%
    set /p "nova=Nova versao, por exemplo 0.1.1 (Enter para manter): "
)
if not defined nova set "nova=%versao%"
set nova | "%SystemRoot%\System32\findstr.exe" /r /x /i "nova=[0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*" >nul
if errorlevel 1 (
    echo Versao invalida. Use tres numeros separados por pontos.
    goto falha
)
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto semvs
set "vsdir="
for /f "usebackq delims=" %%V in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath`) do set "vsdir=%%V"
if not defined vsdir goto semvs
call "%vsdir%\VC\Auxiliary\Build\vcvars64.bat" || goto falha
if not "%nova%"=="%versao%" >versao.txt echo %nova%
cmake --preset x64-release || goto falha
set "alvo=portable"
if /i "%~2"=="instalador" set "alvo=instalador"
cmake --build out/build/x64-release --target %alvo% || goto falha
echo.
echo Arquivo gerado: "%CD%\out\DevRunnerc-%nova%-portable.exe"
if "%alvo%"=="instalador" echo Arquivo gerado: "%CD%\out\DevRunnerc-%nova%-setup.exe"
popd
if "%~1"=="" pause
exit /b 0

:semvs
echo Instale o Visual Studio com MSVC x64 e ferramentas CMake para C++.
:falha
echo Falha ao gerar o pacote do DevRunnerc.
popd
if "%~1"=="" pause
exit /b 1
