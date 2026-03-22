@echo off
echo.
echo  ==========================================
echo   FlowCare C to WebAssembly Build Script
echo  ==========================================
echo.

REM Create output folder
if not exist public mkdir public

echo [1/2] Compiling C to WebAssembly using Emscripten...
echo.

emcc c/cooler.c c/main.c ^
  -o public/flowcare.js ^
  -s WASM=1 ^
  -s EXPORTED_RUNTIME_METHODS=["cwrap","ccall"] ^
  -s ALLOW_MEMORY_GROWTH=1 ^
  -s MODULARIZE=0 ^
  -s ENVIRONMENT=web ^
  -O2

if %errorlevel% neq 0 (
    echo.
    echo  ERROR: Compilation failed!
    echo  Make sure Emscripten is activated: run emsdk_env.bat first
    pause
    exit /b 1
)

echo.
echo [2/2] Build complete!
echo.
echo  Files generated in public/:
echo    - flowcare.js   (JavaScript glue code)
echo    - flowcare.wasm (Compiled C WebAssembly)
echo.
echo  Now open public/index.html in your browser
echo  OR run a local server:
echo    npx serve public
echo    python -m http.server 3000 --directory public
echo.
pause
