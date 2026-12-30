@echo off
cd /d "%~dp0"
"C:\Program Files\qemu\qemu-system-i386.exe" -name "Minecraft 3D ASM (debug)" -m 128 -drive file=game.img,format=raw,if=floppy,index=0 -boot a -vga std -display sdl -rtc base=localtime -device isa-debug-exit,iobase=0xF4,iosize=0x04 -debugcon stdio
