#!/usr/bin/env python3
"""Exercise the Linux CLI using tiny, self-contained ARM ELF programs.

The programs use Linux write and exit syscalls.  No cross compiler or guest
libraries are required, so the test also runs on build hosts without an ARM
toolchain. The Thumb entry bit deliberately exercises ELF mode selection.
"""
import pathlib
import struct
import subprocess
import sys
import tempfile


def make_elf32(words, message, thumb=False):
    base, offset = 0x10000, 0x100
    code = struct.pack('<' + ('H' if thumb else 'I') * len(words), *words) + message
    header = struct.pack('<16sHHIIIIIHHHHHH', b'\x7fELF\x01\x01\x01',
                         2, 40, 1, (base + offset) | thumb, 52, 0, 0x05000000,
                         52, 32, 1, 0, 0, 0)
    program = struct.pack('<IIIIIIII', 1, 0, base, base,
                          offset + len(code), offset + len(code), 5, 0x1000)
    return (header + program).ljust(offset, b'\0') + code


def make_elf64(words, message):
    base, offset = 0x10000, 0x100
    code = struct.pack('<' + 'I' * len(words), *words) + message
    header = struct.pack('<16sHHIQQQIHHHHHH', b'\x7fELF\x02\x01\x01',
                         2, 183, 1, base + offset, 64, 0, 0, 64, 56, 1, 0, 0, 0)
    program = struct.pack('<IIQQQQQQ', 1, 5, 0, base, base,
                          offset + len(code), offset + len(code), 0x1000)
    return (header + program).ljust(offset, b'\0') + code


def main():
    emulator = pathlib.Path(sys.argv[1]).resolve()
    arm = b'ARM32 says hi\n'
    thumb = b'Thumb says hi\n'
    a64 = b'AArch64 says hi\n'
    # Each program writes its appended string, then exits with a distinct code.
    fixtures = (
        ('arm32', make_elf32((0xe3a00001, 0xe28f1014, 0xe3a02000 | len(arm),
                              0xe3a07004, 0xef000000, 0xe3a00007, 0xe3a07001, 0xef000000), arm), arm, 7),
        ('thumb', make_elf32((0x2001, 0xa103, 0x2200 | len(thumb), 0x2704,
                              0xdf00, 0x200b, 0x2701, 0xdf00), thumb, True), thumb, 11),
        ('arm64', make_elf64((0xd2800020, 0x100000e1, 0xd2800002 | (len(a64) << 5),
                              0xd2800808, 0xd4000001, 0xd2800120, 0xd2800ba8, 0xd4000001), a64), a64, 9),
    )
    with tempfile.TemporaryDirectory(prefix='cxlinux-arm-elf-') as directory:
        for name, image, expected_output, expected_exit in fixtures:
            path = pathlib.Path(directory) / (name + '.elf')
            path.write_bytes(image)
            result = subprocess.run([str(emulator), '--max-steps', '1000', '--workdir', directory, str(path)],
                                    capture_output=True, timeout=30, check=False)
            if result.returncode != expected_exit or result.stdout != expected_output:
                raise AssertionError(f'{name}: exit={result.returncode}, stdout={result.stdout!r}, '
                                     f'stderr={result.stderr!r}')
            print(f'{name}: output and exit {expected_exit} verified')


if __name__ == '__main__':
    main()
