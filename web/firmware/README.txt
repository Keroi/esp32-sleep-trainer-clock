Place the compiled firmware binaries here to enable the
"Install Clock (Firmware + Config + Images)" button locally:

- bootloader.bin  (offset 0x0)
- partitions.bin  (offset 0x8000)
- boot_app0.bin   (offset 0xe000)
- firmware.bin    (offset 0x10000)

Run `./scripts/build-firmware.sh` from the repository root to compile
and copy these 4 files automatically.
In CI (GitHub Actions), this is handled automatically on deploy to GitHub Pages.
