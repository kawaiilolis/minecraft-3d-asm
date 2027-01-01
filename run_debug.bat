@echo off
setlocal
cd /d "%~dp0"
set "QEMU="
if exist "C:\Program Files\qemu\qemu-system-i386.exe" set "QEMU=C:\Program Files\qemu\qemu-system-i386.exe"
if not defined QEMU if exist "C:\Program Files\qemu\qemu-system-x86_64.exe" set "QEMU=C:\Program Files\qemu\qemu-system-x86_64.exe"
if not defined QEMU for %%I in (qemu-system-i386.exe) do if not "%%~$PATH:I"=="" set "QEMU=%%~$PATH:I"
if not defined QEMU for %%I in (qemu-system-x86_64.exe) do if not "%%~$PATH:I"=="" set "QEMU=%%~$PATH:I"
if not defined QEMU (
    echo QEMU not found. Install QEMU or add qemu-system-i386.exe to PATH.
    pause
    exit /b 1
)
"%QEMU%" -name "Minecraft 3D ASM (debug)" -m 128 -drive file=game.img,format=raw,if=floppy,index=0 -boot a -vga std -display sdl -rtc base=localtime -device isa-debug-exit,iobase=0xF4,iosize=0x04 -debugcon stdio
