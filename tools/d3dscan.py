"""Find D3D's device global and the fence/vblank offsets in default.xbe's D3D section.

Usage: d3dscan.py XBE ANALYSIS_JSON
Reads the section table from antbox's xbe_parser JSON. Prints the most-read absolute
dword in the D3D section (the device pointer, [guess] until confirmed by its uses) and
every 'mov r,[abs]; mov r2,[r+A]; mov r3,[r2]; mov r4,[r+B]' fence-wait pattern.
"""
import json, sys, collections
import capstone
from capstone import x86

xbe, aj = sys.argv[1], sys.argv[2]
data = open(xbe, 'rb').read()
an = json.load(open(aj))
secs = an.get('sections') or an['xbe']['sections']
def sec(name):
    for s in secs:
        if s.get('name') == name:
            return s
    raise SystemExit('no section ' + name)
s = sec('D3D')
def num(v): return int(v, 0) if isinstance(v, str) else v
va = num(s['virtual_addr']); raw = num(s['raw_addr']); size = num(s['raw_size'])
code = data[raw:raw + size]
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
ins = list(md.disasm(code, va))
reads = collections.Counter()
for i in ins:
    for op in i.operands:
        if op.type == x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0 and op.mem.disp > 0x10000:
            reads[op.mem.disp] += 1
print('section D3D va 0x%X size 0x%X, %d instructions' % (va, size, len(ins)))
print('most-used absolute operands:', ', '.join('0x%08X x%d' % kv for kv in reads.most_common(6)))
def mem(op): return op.type == x86.X86_OP_MEM
for k in range(len(ins) - 3):
    a, b, c, d = ins[k:k + 4]
    if not all(x.mnemonic == 'mov' for x in (a, b, c, d)): continue
    try:
        if not (mem(a.operands[1]) and a.operands[1].mem.base == 0): continue
        r = a.operands[0].reg
        if not (mem(b.operands[1]) and b.operands[1].mem.base == r): continue
        r2 = b.operands[0].reg
        if not (mem(c.operands[1]) and c.operands[1].mem.base == r2 and c.operands[1].mem.disp == 0): continue
        if not (mem(d.operands[1]) and d.operands[1].mem.base == r): continue
    except (IndexError, capstone.CsError):
        continue
    print('fence pattern at 0x%08X: device [0x%08X], consumed ptr +0x%X, submitted +0x%X'
          % (a.address, a.operands[1].mem.disp, b.operands[1].mem.disp, d.operands[1].mem.disp))
