"""Candidate function starts reached only by pointer: every dword in default.xbe whose value
lands in an executable section, outside every detected function body, at a clean start
(after a ret / ret n / jmp / int3 / nop or 0-padding), and that disassembles to at least 4
instructions without hitting invalid bytes. Prints candidates with where they're referenced.

Usage: ptrscan.py XBE ANALYSIS_JSON FUNCTIONS_JSON [SEEDS_JSON]
Verify each by hand before seeding (each seed carries its evidence)."""
import json, struct, sys, bisect
import capstone
xbe, aj, fj = sys.argv[1:4]
seeds = set()
if len(sys.argv) > 4:
    seeds = {int(x['start'], 16) for x in json.load(open(sys.argv[4]))}
d = open(xbe, 'rb').read()
an = json.load(open(aj)); num = lambda v: int(v, 0) if isinstance(v, str) else v
secs = [(s['name'], num(s['virtual_addr']), num(s['raw_addr']), num(s['raw_size']))
        for s in an['sections'] if s.get('executable')]
code = [(n, va, raw, sz) for n, va, raw, sz in secs if n not in ('.rdata', '.data', 'DOLBY')]
def sec_of(v):
    for n, va, raw, sz in code:
        if va <= v < va + sz: return n, va, raw
    return None
fs = json.load(open(fj)); fn = sorted((num(x['start']), num(x['end'])) for x in fs)
starts = [a for a, _ in fn]; startset = set(starts) | seeds
def inside(v):
    i = bisect.bisect_right(starts, v) - 1
    return i >= 0 and fn[i][0] < v < fn[i][1]
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
cands = {}
for o in range(len(d) - 3):
    v = struct.unpack_from('<I', d, o)[0]
    if v in startset or v in cands: 
        if v in cands: cands[v].append(o)
        continue
    s = sec_of(v)
    if not s or inside(v): continue
    n, va, raw = s; fo = raw + v - va
    prev = d[fo - 1] if fo > raw else 0xC3
    clean = prev in (0xC3, 0xCC, 0x90) or (fo - 3 >= raw and d[fo - 3] == 0xC2)
    if not clean: continue
    ins = list(md.disasm(d[fo:fo + 48], v))
    if len(ins) < 4 or ins[0].mnemonic in ('int3', 'nop') or ins[0].bytes[:2] == b'\x00\x00': continue
    if ins[0].mnemonic == 'lea' and ins[0].op_str in ('ecx, [ecx]', 'esp, [esp]', 'edx, [edx]', 'ebx, [ebx]'): continue
    cands[v] = [o]
for v in sorted(cands):
    n = sec_of(v)[0]
    first = next(md.disasm(d[sec_of(v)[2] + v - sec_of(v)[1]:][:16], v))
    print('0x%08X %-9s refs %d (file %s)  %s %s' % (v, n, len(cands[v]), ','.join(hex(x) for x in cands[v][:3]), first.mnemonic, first.op_str))
