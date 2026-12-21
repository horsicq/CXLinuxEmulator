# CXLinuxEmulator

Run static Linux ELF programs for i386, x86-64, ARM32 EABI, AArch64 and MIPS32 o32.

## Run

```sh
CXLinuxEmulator program.elf
```

Use `CXLinuxEmulatorTUI` for the terminal interface or `CXLinuxEmulatorGUI` for the desktop interface. Use `--workdir` for guest files and `--trace` to show guest instructions.

## Build and package

Keep the required libraries in a sibling `_mylibs/` directory (`cdisasm`, `xxbyte`, `xxemul`, `xxfclib`, `xxwidgets`, `xxdebugscript`, and `xxdebug`). Keep [CXEmulator](https://github.com/horsicq/CXEmulator) beside this checkout. The Linux GUI requires GTK 3 development headers.

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --config Release
```

Run `bash packaging/linux.sh` on Linux or `packaging\windows.cmd` on Windows. The archive is written to `release/`.
