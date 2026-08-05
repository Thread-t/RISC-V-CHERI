#!/usr/bin/env python3
"""
Convert CHERI-QEMU '-d instr' trace output into the TestRIG .4byte input
format:

    .4byte 0x<hex>  # <disassembly>
    ...
    # Test end
"""
import sys
import re
import argparse
from collections import deque

instr_re = re.compile(
    r'^\[(\d+):(\d+)\]\s+0x([0-9a-fA-F]+):\s+([0-9a-fA-F]+)\s+(\S+)\s*(.*)$'
)


def parse_instructions(path):
    with open(path, 'r', errors='replace') as f:
        for line in f:
            m = instr_re.match(line)
            if not m:
                continue
            _hart, _tid, pc, hexword, mnem, rest = m.groups()
            if '#' in rest:
                operands, _comment = rest.split('#', 1)
                operands = operands.strip()
            else:
                operands = rest.strip()
            disasm = f"{mnem} {operands}".strip()
            yield int(pc, 16), hexword.lower(), disasm


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('trace_file')
    ap.add_argument('--tail', type=int, default=None,
                     help='only emit the last N executed instructions')
    ap.add_argument('--from-pc', type=lambda x: int(x, 16), default=None,
                     help='only emit instructions at/after this PC (hex)')
    ap.add_argument('--to-pc', type=lambda x: int(x, 16), default=None,
                     help='only emit instructions at/before this PC (hex)')
    ap.add_argument('--header', default='QCVENGINE_TEST_V2.0',
                     help='header line after the #> marker')
    args = ap.parse_args()

    gen = parse_instructions(args.trace_file)

    if args.from_pc is not None or args.to_pc is not None:
        def filtered():
            for pc, hexword, disasm in gen:
                if args.from_pc is not None and pc < args.from_pc:
                    continue
                if args.to_pc is not None and pc > args.to_pc:
                    break
                yield pc, hexword, disasm
        gen = filtered()

    print(f"#>{args.header}")

    if args.tail is not None:
        buf = deque(maxlen=args.tail)
        for item in gen:
            buf.append(item)
        for pc, hexword, disasm in buf:
            print(f".4byte 0x{hexword.zfill(8)} # {disasm}")
    else:
        for pc, hexword, disasm in gen:
            print(f".4byte 0x{hexword.zfill(8)} # {disasm}")

    print("# Test end")


if __name__ == '__main__':
    main()
