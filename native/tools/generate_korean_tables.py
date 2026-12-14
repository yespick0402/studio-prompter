#!/usr/bin/env python3
"""Generate deterministic strict two-byte mapping tables at build time.
Python stdlib encodings only. No Python/runtime data files in packaged app.
Reject aliases that do not encode back to the exact input bytes.
"""
import pathlib
import sys

def table(codec, lo, hi, trail_lo, trail_hi):
    result = []
    for lead in range(lo, hi + 1):
        for trail in range(trail_lo, trail_hi + 1):
            raw = bytes((lead, trail))
            try:
                text = raw.decode(codec, errors="strict")
                code = ord(text) if len(text) == 1 else 0
                if not (0 < code <= 0xffff and not 0xd800 <= code <= 0xdfff and text.encode(codec, errors="strict") == raw):
                    code = 0
            except UnicodeError:
                code = 0
            result.append(code)
    return result

def emit(name, values):
    rows = [",".join(f"0x{x:04x}" for x in values[i:i+16]) for i in range(0,len(values),16)]
    return f"inline constexpr unsigned short {name}[] = {{\n" + ",\n".join(rows) + "\n};\n"

cp = table("cp949",0x81,0xfe,0x41,0xfe)
eu = table("euc_kr",0xa1,0xfe,0xa1,0xfe)
assert len(cp)==126*190 and len(eu)==94*94
assert sum(bool(x) for x in cp)>17000 and sum(bool(x) for x in eu)>8000
out = pathlib.Path(sys.argv[1])
out.parent.mkdir(parents=True,exist_ok=True)
out.write_text("#pragma once\nnamespace prompter::txt::detail {\n"+emit("Cp949",cp)+emit("EucKr",eu)+"}\n",encoding="ascii",newline="\n")
print(f"KOREAN_TABLES cp949={sum(bool(x) for x in cp)} euc_kr={sum(bool(x) for x in eu)}")
