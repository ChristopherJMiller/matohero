# RenderCapsule 0x5aea90 notes (round 3, rewrite)
Start 18.36%; now 35.61% (frame 0x1d4 vs orig 0x214). fgroup: 1 paired SAME, 0 DIFFERENT; nanarm: no compares; regress clean.
Original (PS2 stdump: Height, Pa, Pb, Qa, Qb, Ra, Rb VuVecs; RenderLine(A,B,Colour,mtx) inlined x4; vv[2] per line):
- 4 lines, each VuVec pair copied (3 dwords) into NUVTX_TC1[2] then NuRndrLine3d(vtx,0,mtx).
- Vectors: Pa@0x70 (s0*cs, y0, s0*sn), Pb@0x60 (s1*cs, y1, s1*sn), Ra@0x20 (= Pa values), Qa@0x40 (s0*cs2, y0, s0*sn2).
  Lat==4: Sa = Ra + Height(0, HL+HL, 0); line(Ra,Sa); Sb = Qa + Height2; line(Sa,Sb). Then line(Pa,Pb), line(Ra,Qa).
Tried (score):
- hand Line() with NUVTX floats (old) 18.4; RenderLineMtx(VuVec&,VuVec&,...) forceinline + VuVec locals 20.2
- s0 = Radius * LUT(..) in each arm (original loads Radius first, fmul table): 23.7
- cs/sn locals -> repeated inline LUT(Ang)/LUT(Ang-0x4000) (original CSEs the table address): 28.3
- int Next = Ang + 0x2000 shared by LUT(Next) and Last = Next - 0x4000; Ang = Next (stops the compiler rebasing Ang to start at 0): 31.1
- s0*LUT products written out twice (Ra.x, Pa.x) instead of x/z locals (local x: 28.3): 34.2
- Pa.x assigned first: 35.6.  Two separate Height vectors: neutral (+0.04).
- Ra + Height vs Height + Ra: identical code. Sa declared then assigned (copy) or explicit Hc copy: 29.3 (frame 0x1f4, closer, but score drops: the copies don't land like the original's).
Left:
- First A=s0*cs: original spills it (fst [0x5c]) and later copies it into Ra.x via a register, while B stays on the x87 stack; ours stores to Pa.x directly.
- In the Lat<4/else arms the original re-copies (load/store same value) Pa.z, Pb.x/z, Ra.x/z, Qa.x/z around the y stores: unexplained (a struct reassign?).
- Lat==4 block: original builds two Height temps (stores of 0, copy to a second VuVec at 0xd0/0xa0, adds read the copy) and the sums go through result temps 0x90/0x94/0x98; ours folds all that (about 360 B shorter). Frame 0x40 short.
