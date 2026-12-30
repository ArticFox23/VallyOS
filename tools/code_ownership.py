#!/usr/bin/env python3
"""Report first-party implementation versus vendored crypto and trust data."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE_SUFFIXES = {".c", ".h", ".s"}


def count(paths):
    files = list(paths)
    return sum(len(path.read_text(encoding="utf-8", errors="replace").splitlines())
               for path in files), len(files)


own_paths = (path for folder in (ROOT / "kernel", ROOT / "boot" / "uefi")
             for path in folder.rglob("*")
             if path.is_file() and path.suffix.lower() in SOURCE_SUFFIXES
             and path.name != "ca_roots.c")
trust_path = ROOT / "kernel" / "ca_roots.c"
vendor_paths = (path for path in (ROOT / "third_party" / "bearssl" / "src").rglob("*.c")
                if path.name != "sysrng.c")
own_lines, own_files = count(own_paths)
trust_lines, _ = count([trust_path] if trust_path.is_file() else [])
vendor_lines, vendor_files = count(vendor_paths)
implementation_total = own_lines + vendor_lines
bundle_total = implementation_total + trust_lines
print(f"First-party kernel/UEFI implementation: {own_lines} lines ({own_files} files)")
print(f"Generated Mozilla CA trust data: {trust_lines} lines")
print(f"Bundled BearSSL C source: {vendor_lines} lines ({vendor_files} files)")
print(f"First-party implementation share (trust data excluded): {100 * own_lines / implementation_total:.2f}%")
print(f"First-party source plus trust-data share: {100 * (own_lines + trust_lines) / bundle_total:.2f}%")
print("Scope: source lines, not object-code bytes; follows Makefile BearSSL source selection.")
