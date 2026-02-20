@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

echo =========================================
echo  Material Compilation Script
echo =========================================
echo.

:: -----------------------------------------------
:: Set the active material to bundle into resources
:: Only ONE material can be the default at a time
:: (Material::Builder expects a single-material package)
:: -----------------------------------------------
set ACTIVE_MATERIAL=simpleLit

set MATC=.\matc.exe
set RESGEN=.\resgen.exe
set ERROR_COUNT=0

set MATC_FLAGS=

:: Step 1: Compile all .mat files to .filamat
for %%F in (*.mat) do (
    echo Compiling %%~nF.mat ...
    %MATC% %MATC_FLAGS% -o "%%~nF.filamat" "%%F"
    if !ERRORLEVEL! NEQ 0 (
        echo   ERROR: Failed to compile %%F
        set /a ERROR_COUNT+=1
    ) else (
        echo   OK: %%~nF.filamat
    )
)

echo.

:: Step 2: Generate resources.c / resources.h / resources.bin from the active material
:: Uses a SINGLE resgen call to avoid double-wrapping the archive data.
:: The filamat is copied to "resources.filamat" so the generated symbol names
:: become RESOURCES_RESOURCES_DATA / RESOURCES_RESOURCES_SIZE (matching the C++ code).
echo Packaging %ACTIVE_MATERIAL%.filamat into resources ...
copy /Y "%ACTIVE_MATERIAL%.filamat" "resources.filamat" >nul
%RESGEN% -qcx . -p resources resources.filamat
if %ERRORLEVEL% NEQ 0 (
    echo   ERROR: resgen failed!
    set /a ERROR_COUNT+=1
) else (
    echo   OK: resources.c / resources.h generated
)
)

echo.
if %ERROR_COUNT% EQU 0 (
    echo =========================================
    echo  All materials compiled successfully!
    echo =========================================
) else (
    echo =========================================
    echo  Completed with %ERROR_COUNT% error(s)
    echo =========================================
)
