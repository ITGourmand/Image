@echo off
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
set "ROOT_DIR=%SCRIPT_DIR%.."

if not defined EMSDK_PATH (
    set "EMSDK_PATH=J:\EMSCRIPTEN\emsdk"
)

if exist "%EMSDK_PATH%\emsdk_env.bat" (
    call "%EMSDK_PATH%\emsdk_env.bat"
)

where emcc >nul 2>nul
if errorlevel 1 (
    echo [!] emcc introuvable.
    echo     Installe/active Emscripten ou modifie EMSDK_PATH dans ce fichier.
    goto :fail
)

pushd "%SCRIPT_DIR%" >nul

echo --- Compilation GD_Library vers WebAssembly ---

set "INCLUDES=-I%ROOT_DIR% -I%ROOT_DIR%\stb"
set "SOURCES=%SCRIPT_DIR%bindings.cpp %ROOT_DIR%\Pixel.cpp %ROOT_DIR%\Filter.cpp %ROOT_DIR%\FilterRemap.cpp %ROOT_DIR%\Image.cpp %ROOT_DIR%\PaletteIO.cpp %ROOT_DIR%\Transformer.cpp %ROOT_DIR%\Utils.cpp %ROOT_DIR%\mixbox.cpp"
set "EMCC_FLAGS=-std=c++23 -O3 --bind -s WASM=1 -s ALLOW_MEMORY_GROWTH=1 -s MODULARIZE=1 -s EXPORT_NAME=\"createGdModule\" -s FILESYSTEM=1 -s ENVIRONMENT=web,worker,node"

call emcc %SOURCES% %INCLUDES% %EMCC_FLAGS% -o "%SCRIPT_DIR%gd_core.js"

if errorlevel 1 (
    popd >nul
    goto :fail
)

echo.
echo [OK] Succes ! gd_core.js et gd_core.wasm ont ete generes dans %SCRIPT_DIR%
popd >nul
goto :end

:fail
echo.
echo [!] Echec de la compilation.

:end
if /I not "%~1"=="--no-pause" pause
endlocal
