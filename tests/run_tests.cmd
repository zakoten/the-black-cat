@echo off
rem Builds and runs the game rule tests with the Visual Studio compiler.
setlocal
cd /d "%~dp0"
set VCVARS=%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat
if not exist "%VCVARS%" (echo Cannot find vcvars64.bat: check the Visual Studio path & exit /b 1)
call "%VCVARS%" >nul
if not exist out mkdir out
cl /nologo /W4 /EHsc /utf-8 /I..\app /Feout\test_model.exe /Foout\ test_model.cpp ..\app\core\gad_model.cpp ..\app\core\gad_storage.cpp ..\app\core\gad_sun.cpp || exit /b 1
out\test_model.exe
