# MINECRAFT 3D ASM build script (pure NASM): kernel -> boot -> 1.44MB floppy image
$ErrorActionPreference = "Stop"
$dir = $PSScriptRoot
$nas = $null
foreach ($c in @("$env:LOCALAPPDATA\bin\NASM\nasm.exe", "C:\Program Files\NASM\nasm.exe")) {
    if (Test-Path $c) { $nas = $c; break }
}
if (-not $nas) {
    $cmd = Get-Command nasm -ErrorAction SilentlyContinue
    if ($cmd) { $nas = $cmd.Source }
}
if (-not $nas) { throw "NASM not found" }
Set-Location $dir

# 1. kernel
& $nas -f bin kernel.asm -l kernel.lst -o kernel.bin
if ($LASTEXITCODE -ne 0) { throw "kernel.asm failed to assemble" }
$klen = (Get-Item kernel.bin).Length
$sectors = [math]::Ceiling($klen / 512)
Write-Host "kernel.bin: $klen bytes -> $sectors sectors"
if ($sectors -gt 2400) { throw "kernel too large ($klen bytes)" }

# 2. boot sector with KERNEL_SECTORS define
& $nas -f bin "-dKERNEL_SECTORS=$sectors" boot.asm -o boot.bin
if ($LASTEXITCODE -ne 0) { throw "boot.asm failed to assemble" }
$blen = (Get-Item boot.bin).Length
if ($blen -ne 512) { throw "boot.bin is $blen bytes (expected 512)" }

# 3. pad kernel to sector multiple and build 1.44MB floppy image
$imgSize = 1474560
$img = [byte[]]::new($imgSize)
$boot = [System.IO.File]::ReadAllBytes("$dir\boot.bin")
[Array]::Copy($boot, 0, $img, 0, 512)
$kbytes = [System.IO.File]::ReadAllBytes("$dir\kernel.bin")
$padded = New-Object byte[] ($sectors * 512)
[Array]::Copy($kbytes, 0, $padded, 0, $kbytes.Length)
[Array]::Copy($padded, 0, $img, 512, $padded.Length)
[System.IO.File]::WriteAllBytes("$dir\game.img", $img)
Write-Host "game.img built OK: $imgSize bytes (boot 512 + kernel $($padded.Length))"
