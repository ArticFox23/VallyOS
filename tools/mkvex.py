"""Wrap position-independent x86-64 code in a VallyOS VEX1 executable."""
import argparse
import pathlib
import struct

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("code", type=pathlib.Path)
parser.add_argument("output", type=pathlib.Path)
parser.add_argument("--data", type=pathlib.Path)
parser.add_argument("--entry", type=int, default=0)
parser.add_argument("--ipc", action="store_true", help="request IPC permission")
args = parser.parse_args()
code = args.code.read_bytes()
data = args.data.read_bytes() if args.data else b""
if not 0 < len(code) <= 4096 or len(data) > 4096 or not 0 <= args.entry < len(code):
    parser.error("code and data must fit one page each, and entry must be inside code")
header = struct.pack("<6I", 0x31584556, 1, len(code), len(data), args.entry, int(args.ipc))
args.output.write_bytes(header + code + data)
