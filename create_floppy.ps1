# Create 1.44MB floppy disk image with boot sector + kernel
$imgSize = 1474560
$img = [byte[]]::new($imgSize)

$boot = [System.IO.File]::ReadAllBytes("boot.bin")
[Array]::Copy($boot, 0, $img, 0, $boot.Length)

$kernel = [System.IO.File]::ReadAllBytes("kernel.bin")
[Array]::Copy($kernel, 0, $img, 512, $kernel.Length)

[System.IO.File]::WriteAllBytes("game.img", $img)
Write-Host "Floppy image created: game.img ($imgSize bytes)"