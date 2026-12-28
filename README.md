# CXLinuxEmulator

Run Linux programs (ELF) for i386, x86-64, ARM32 EABI, AArch64, MIPS, PowerPC, RISC-V and SPARC on another system, with modeled user-space services: files, processes, threads, signals, time and sockets. Static programs run by themselves. Dynamically linked programs for i386, x86-64, ARM32 and AArch64 use the loader and the libraries of a real Linux system, which you supply.

## Run

```sh
CXLinuxEmulator program
CXLinuxEmulator --root DIR program arguments
```

`DIR` is a folder with the unpacked system files of a Linux distribution for the same processor (`lib`, `bin`, `usr`), for example the "mini root filesystem" of Alpine Linux. Links in it must be real files: replace each symbolic link by a copy of its target. The files are not part of this project.

A program can start others, for example a shell with pipelines: `--root DIR DIR/bin/sh`.

Job control works in such a shell on i386, x86-64, ARM32 and AArch64: Ctrl+Z stops the program in front, `jobs` lists the stopped ones, `fg` and `bg` let them go on, and Ctrl+C ends the program in front, not the emulator. Close the window or type `exit` to leave the shell; in the terminal interface, Ctrl+] closes the emulator.

Use `CXLinuxEmulatorTUI` for the terminal interface or `CXLinuxEmulatorGUI` for the desktop interface. Use `--workdir` to set the host directory available to guest file operations; the program sees it as `/workdir`. Use `--trace` to show guest instructions.

## Limits

- Several processes and threads need i386, x86-64, ARM32 or AArch64; at most 64 processes run at once. The machine state cannot be saved while there is more than one.
- Sockets connect only the processes of one emulator run; `socketpair`, `sendmsg`, `recvmsg`, `epoll` and `eventfd` are not there.
- There are no pseudo-terminals (`script`), and `/proc` has only `self/exe`, `self/fd` and `self/auxv` (`ps`, `top` do not work).
- Links and special files cannot be made, and file permissions are not kept.

## Build and package

Initialize the pinned dependencies under `dep/`. The Linux GUI requires GTK 3 development headers.

```sh
git submodule update --init --recursive
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --config Release
```

The maintained layout also works with a sibling `_mylibs/` directory and CXEmulator beside this checkout.

Run `bash packaging/linux.sh` on Linux or `packaging\windows.cmd` on Windows. The archive is written to `release/`.
