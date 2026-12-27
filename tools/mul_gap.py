#!/usr/bin/env python3
"""Put a nop between a 32-bit integer multiplication and a load or a VFP-to-core move.

GCC runs this in front of the assembler (platform/3ds/mul_gap.specs.in) with the assembler's
command line, the link-time (LTO) code included. It gives the assembler an edited copy of
the .s file.

Why, measured on a New 3DS: the console loses the product in

    vcvt.s32.f32 s15, s15 ; asr r3, r8, #1
    mul  r3, r2, r3
    vmov r1, s15            @ at once after the mul
    sub  r9, r3, r1         @ reads both: it gets the r3 from BEFORE the mul

every single time, and about once in 6000 in

    mul r3, r2, r3 ; ldr r12, [...] ; vcvt.s32.f32 s14, s14 ; add r9, r12, r3

(a Luma dump of a 2DS shows this one). mla and smulbb fail too, smull and umull do not.
One instruction in between cures it: 0 in 2.4 million. It is in none of ARM's published
errata, and GCC has no option for it.
"""
import os
import re
import subprocess
import sys
import tempfile

COND = r"(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?"
MUL = re.compile(
    r"\s*(?:mul|mla|mls|smul[bt][bt]|smla[bt][bt]|smulw[bt]|smlaw[bt]|smm(?:ul|la|ls)r?|smu[as]dx?|sml[as]dx?)s?"
    + COND + r"\s", re.I)
CORE = r"(?:r\d+|sl|fp|ip|sp|lr)\b"
RISKY = re.compile(r"\s*(?:ldr\w*\s|ldm\w*\s|pop\s|vmov" + COND + r"(?:\.\w+)?\s+" + CORE + r"|(?:vmrs|fmr[sx]|fmrrd)\w*\s)", re.I)
# Lines with no instruction: blank, a comment, a directive, a label.
EMPTY = re.compile(r"\s*(?:$|[@#]|\.(?!L\w+\s*=)|[\w.$]+:\s*(?:@.*)?$)")


def add_gaps(lines):
    out, after_mul, added = [], False, 0
    for line in lines:
        if not EMPTY.match(line):
            if after_mul and RISKY.match(line):
                out.append("\tnop\t@ mul_gap.py\n")
                added += 1
            after_mul = bool(MUL.match(line))
        out.append(line)
    return out, added


def main():
    command = sys.argv[1:]
    with tempfile.TemporaryDirectory() as folder:
        for i, path in enumerate(command):
            if i == 0 or not path.endswith(".s") or command[i - 1] == "-o":
                continue
            with open(path, encoding="latin-1", newline="") as f:
                lines, added = add_gaps(f.readlines())
            if added:  # A copy: the input may be a source file.
                command[i] = os.path.join(folder, "%d.s" % i)
                with open(command[i], "w", encoding="latin-1", newline="") as f:
                    f.writelines(lines)
        return subprocess.call(command)


if __name__ == "__main__":
    sys.exit(main())
