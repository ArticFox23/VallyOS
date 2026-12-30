#!/usr/bin/env python3
"""Report first-party versus bundled BearSSL source line counts."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE_SUFFIXES = {".c", ".h", ".s"}


def count(paths):
    files = list(paths)
    return sum(len(path.read_text(encoding="utf-8", errors="replace").splitlines())
               for path in files), len(files)


own_paths = (path for folder in (ROOT / "kernel", ROOT / "boot" / "uefi")
             for path in folder.rglob("*")
             if path.is_file() and path.suffix.lower() in SOURCE_SUFFIXES)
vendor_paths = (path for path in (ROOT / "third_party" / "bearssl" / "src").rglob("*.c")
                if path.name != "sysrng.c")
own_lines, own_files = count(own_paths)
vendor_lines, vendor_files = count(vendor_paths)
total = own_lines + vendor_lines
print(f"First-party kernel/UEFI source: {own_lines} lines ({own_files} files)")
print(f"Bundled BearSSL C source candidates: {vendor_lines} lines ({vendor_files} files)")
print(f"First-party share of source-only total: {100 * own_lines / total:.2f}%")
print("Scope: source lines, not object-code bytes; follows Makefile BearSSL source selection.")
