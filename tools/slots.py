#!/usr/bin/env python3
"""Per-slot stack reference tables for one function, the original's and ours, to tell a
slot-numbering difference from a scheduling one.

  tools/slots.py 0xADDR [-v]      from the repo root, after tools/build.py and a reccmp --json run

Each frame slot is named S<n>, entry-relative (a bigger S is a lower address), with its number
of memory references, the first and last instruction index, its access size and the kinds of
reference in order (w store, r read, a lea). The same slots with the same profiles in another
order is a slot-numbering difference: MSVC 7.1 numbers slots by size class ascending, then
memory references in the final code descending, then last reference ascending
(docs/matching.md). Identical tables mean the `[esp+N]` differences come from scheduling
(where `add esp` or a `lea`/`push` lands), not from slots. Written by the 2026-11-28 slot-rule
research (its experiments: build/scratch/slotrule-research/)."""
import os
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import sys,re
import pefile,capstone
addr=int(sys.argv[1],16)
verbose="-v" in sys.argv
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
def load(path,a):
    pe=pefile.PE(path,fast_load=True); base=pe.OPTIONAL_HEADER.ImageBase
    return pe.get_memory_mapped_image(),base
def analyze(path,a,ours=False):
    data,base=load(path,a)
    if ours:
        # map orig addr -> our addr via reccmp json? use build/report.json
        import json
        rep=json.load(open("build/report.json"))
        for e in rep["data"]:
            if int(e["address"],16)==a:
                a2=int(e["recomp"],16); break
        else: return None
        a=a2
    code=data[a-base:a-base+0x6000]
    ins=list(md.disasm(code,a))
    depth=0; dmap={}; end=a
    lines=[]; pending_end=a
    term=False
    maxt=a
    refs={}
    for i,x in enumerate(ins):
        if x.address in dmap and term: depth=dmap[x.address]
        if x.address>maxt and term and x.address not in dmap and x.mnemonic in("int3","nop") : break
        m,o=x.mnemonic,x.op_str
        mm=re.match(r"(?:j\w+|jmp) (0x[0-9a-f]+)$",f"{m} {o}")
        if mm and m.startswith("j"):
            t=int(mm.group(1),16); dmap.setdefault(t,depth); maxt=max(maxt,t)
        def sl(mo):
            return "[S%d]"%(depth-int(mo.group(1),0))
        o2=re.sub(r"\[esp \+ (0x[0-9a-f]+|\d+)\]",sl,o)
        o2=re.sub(r"\[esp\]",lambda mo:"[S%d]"%depth,o2)
        for r in re.finditer(r"\[S(-?\d+)\]",o2):
            s=int(r.group(1))
            if s<=0: continue
            sz=4
            if "byte ptr" in o2: sz=1
            elif "qword ptr" in o2: sz=8
            elif "dword ptr" not in o2 and "word ptr" in o2: sz=2
            if m=="lea": kind="a"
            elif m in("fstp","fst","fistp","fist") or re.match(r"\w+ \w+ ptr \[S\d+\],",f"{m} {o2}") and m in("mov",): kind="w"
            elif m=="mov" and o2.split(",")[0].strip().endswith("]") : kind="w"
            else: kind="r"
            refs.setdefault(s,[]).append((i,kind,sz,m))
        lines.append((x.address,m,o2))
        term = m in("ret","jmp")
        if m=="push": depth+=4
        elif m=="pop": depth-=4
        elif m=="sub" and o.startswith("esp, "): depth+=int(o[5:],0)
        elif m=="add" and o.startswith("esp, "): depth-=int(o[5:],0)
        if m=="ret" and x.address>=maxt and not any(t>x.address for t in dmap): break
    return refs,lines
for which,path,ours in (("orig","orig/Bionicle.exe",False),("ours","build/Bionicle.exe",True)):
    r=analyze(path,addr,ours)
    if r is None: print(which,"no address"); continue
    refs,lines=r
    print("==",which,len(lines),"instrs")
    for s in sorted(refs,reverse=True):
        rr=refs[s]
        kinds="".join(k for i,k,sz,m in rr)
        if verbose: print("     ",[(i,k) for i,k,sz,m in rr])
        print("  S%-4d n=%-2d first=%-4d last=%-4d sz=%d %s %s"%(s,len(rr),rr[0][0],rr[-1][0],max(x[2] for x in rr),kinds,"/".join(sorted(set(x[3] for x in rr)))))
