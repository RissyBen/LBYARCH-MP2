@echo off
echo [1/3] Assembling accel.asm (NASM win64)...
nasm -f win64 accel.asm -o accel.obj
if %errorlevel% neq 0 (
    echo ERROR: NASM assembly failed.
    exit /b %errorlevel%
)

echo [2/3] Compiling main.c (GCC x86-64)...
gcc -c main.c -o main.obj -Wall -Wextra -m64
if %errorlevel% neq 0 (
    echo ERROR: GCC compilation failed.
    exit /b %errorlevel%
)

echo [3/3] Linking main.obj and accel.obj -^> accel.exe...
gcc main.obj accel.obj -o accel.exe -m64 -lm
if %errorlevel% neq 0 (
    echo ERROR: Linking failed.
    exit /b %errorlevel%
)

echo Build successful: accel.exe created.
