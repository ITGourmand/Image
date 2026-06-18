@echo off
:: Modifie ce chemin vers ton installation actuelle
set EMSDK_PATH=J:\EMSCRIPTEN\emsdk
call "%EMSDK_PATH%\emsdk_env.bat"

echo --- Compilation GD_Library vers WebAssembly ---

:: 1. Chemins des Headers (on pointe vers le dossier courant si tout est à la racine)
set INCLUDES=-I.

:: 2. Flags de compilation
:: --bind : Active Embind pour faire le lien C++/JS
:: -s MODULARIZE : Permet d'importer la lib proprement comme un module JS
:: -s EXPORT_NAME : Le nom de la fonction d'initialisation en JS
set EMCC_FLAGS=-std=c++23 -O3 --bind -s WASM=1 -s ALLOW_MEMORY_GROWTH=1 -s MODULARIZE=1 -s EXPORT_NAME="createGdModule"

:: 3. Lancement de la compilation
:: On compile bindings.cpp (qui doit inclure Image.h, Filter.h, etc.)
call emcc bindings.cpp ^
    %INCLUDES% ^
    %EMCC_FLAGS% ^
    -o gd_core.js

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [!] Echec de la compilation.
) else (
    echo.
    echo [OK] Succes ! gd_core.js et gd_core.wasm ont ete generes.
)

pause