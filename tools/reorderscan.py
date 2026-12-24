#!/usr/bin/env python3
"""Reorder scan: statement pairs a commit swapped although one writes storage the other reads/writes.
usage: tools/reorderscan.py [--only HASH,...] [--out FILE]   (run from the repo root; needs only git)
Output: JSON lines, one per flagged (commit, function, pair).

An audit aid, not part of counting. It resolves pointer locals and references bound to an address,
whole-struct writes, casts, union members (by name) and calls taking an address, and over-flags by design;
each flagged pair still present in the source is triaged against the original's code (only the original's
order counts). It must flag the four known cases: ReadSplineSet db8a4a38, Creature::NewDefaultMove b8f5d911,
eduicbRenderCheck 33f0970c, FPSPlayer::Terrain 1e4c2c71 (docs/roadmap.md, rounds of 2026-12-05 and round 17).
Rebuilt 2026-12-15 (r17scan); the 2026-12-05 scan.py, which missed the pointer-local case, was lost."""
import re, subprocess, sys, json, itertools

KEYWORDS = {'if','else','while','for','do','switch','case','default','return','break','continue','goto','sizeof',
            'new','delete','static','const','struct','union','enum','unsigned','signed','typedef','class','this',
            'NULL','true','false','extern','register','inline','__forceinline','virtual','int','float','short',
            'char','long','double','void','bool','nullptr'}
BUILTIN = r'(?:unsigned\s+|signed\s+|const\s+)*(?:int|float|short|char|long|double|bool|u8|u16|u32|s8|s16|s32|f32|f64|u64|s64|size_t|uintptr_t)'
def sh(*a):
    return subprocess.run(a, capture_output=True, text=True, errors='replace').stdout

def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), s, flags=re.S)
    s = re.sub(r'//[^\n]*', '', s)
    return s

# ---------------------------------------------------------------- union groups
UNION = {}   # member name -> canonical name (filled from UF)
UF = {}
def ufind(x):
    while UF.get(x, x) != x: x = UF[x]
    return x
def load_unions(texts):
    for t in texts:
        t = strip_comments(t)
        for m in re.finditer(r'\bunion\b[^{;]*\{', t):
            i = m.end(); d = 1; j = i
            while j < len(t) and d:
                d += (t[j] == '{') - (t[j] == '}'); j += 1
            body = t[i:j-1]
            # only top level members of the union body
            top = []; d = 0; cur = ''
            for ch in body:
                if ch == '{': d += 1
                elif ch == '}': d -= 1; continue
                if d == 0: cur += ch
            names = []
            for decl in cur.split(';'):
                mm = re.search(r'([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*$', decl.strip())
                if mm and decl.strip():
                    names.append(mm.group(1))
            if len(names) >= 2 and not ({'x','y','z'} & set(names)):
                for n in names:
                    a, b = ufind(n), ufind(names[0])
                    if a != b: UF[a] = b

# ---------------------------------------------------------------- function / statement splitting
FMARK = re.compile(r'^// FUNCTION: \w+ (0x[0-9a-fA-F]+)', re.M)
def split_functions(text):
    out = {}
    ms = list(FMARK.finditer(text))
    for k, m in enumerate(ms):
        end = ms[k+1].start() if k + 1 < len(ms) else len(text)
        out[m.group(1).lower()] = text[m.end():end]
    return out

def statements(body):
    body = strip_comments(body)
    body = re.sub(r'"(?:\\.|[^"\\])*"', '""', body)
    # drop preprocessor lines
    body = '\n'.join(l for l in body.split('\n') if not l.lstrip().startswith('#'))
    st = []; cur = []; d = 0; stack = [0]; nb = 0; opens = {}; bpar = {0: None}
    for ch in body:
        if ch == '(' or ch == '[': d += 1
        elif ch == ')' or ch == ']': d -= 1
        if d <= 0 and ch in ';{}':
            t = ' '.join(''.join(cur).split())
            if re.match(r'(?:case\b|default\s*:)', t):
                nb += 1; bpar[nb] = bpar[stack[-1]] if len(stack) == 1 else stack[-2]; stack[-1] = nb
            if t: st.append((t, stack[-1]))
            cur = []
            if ch == '{':
                nb += 1; bpar[nb] = stack[-1]
                if t and not re.match(r'(?:case\b|default\s*:)', t): opens[len(st) - 1] = nb
                stack.append(nb)
            if ch == '}' and len(stack) > 1: stack.pop()
            d = max(d, 0)
        else:
            cur.append(ch)
    t = ' '.join(''.join(cur).split())
    if t: st.append((t, stack[-1]))
    return st, opens, bpar

# ---------------------------------------------------------------- expression model
class Info:
    __slots__ = ('preads', 'reads', 'writes', 'calls', 'callw', 'hasglobalread', 'locals_decl')
    def __init__(s):
        s.preads = set(); s.reads = set(); s.writes = set(); s.calls = False; s.callw = set(); s.hasglobalread = set(); s.locals_decl = set()

IDENT = re.compile(r'[A-Za-z_]\w*')
CASTP = re.compile(r'\(\s*(?:(?:struct|const|unsigned|signed|volatile)\s+)*[A-Za-z_][\w:<>]*(?:\s+[A-Za-z_]\w*)*\s*\*+\s*(?:const\s*)?\)')
CASTB = re.compile(r'\(\s*' + BUILTIN + r'\s*\)')
CASTR = re.compile(r'\(\s*(?:(?:struct|const)\s+)*[A-Za-z_][\w:]*\s*&\s*\)')
DECL = re.compile(r'^(?:(?:static|const|unsigned|signed|struct|register)\s+)*([A-Za-z_][\w:<>]*)(\s*[*&]+\s*|\s+)([A-Za-z_]\w*)\s*(\[[^\]]*\])?\s*(=(?!=)|$)')

def clean(e):
    e = e.replace('::', '__SCOPE__')
    for _ in range(3):
        e = CASTP.sub(' ', e); e = CASTB.sub(' ', e); e = CASTR.sub(' ', e)
    e = re.sub(r'\bthis\s*->', '', e)
    return e

class Resolver:
    """alias bindings of one function: name -> (kind, path) where kind in 'ptr'(address of path) 'ref' 'decay'"""
    def __init__(s):
        s.bind = {}     # name -> list of (kind, path tuple)
        s.locals = set()

def parse_chain(e, i):
    """parse a chain starting at e[i] (identifier). returns (elems, j, call_args) ; elems list of ('n',name)|('i',idxexpr)|('->',)|('.')"""
    m = IDENT.match(e, i)
    elems = [m.group(0)]; j = m.end()
    ops = []   # parallel: how each elem was reached
    ops.append('')
    idx_exprs = []
    while True:
        k = j
        while k < len(e) and e[k] == ' ': k += 1
        if e.startswith('->', k) or (e[k:k+1] == '.' and not e[k:k+2].startswith('..')):
            kk = k + (2 if e.startswith('->', k) else 1)
            while kk < len(e) and e[kk] == ' ': kk += 1
            m2 = IDENT.match(e, kk)
            if not m2:
                break
            elems.append(m2.group(0)); ops.append('->' if e.startswith('->', k) else '.'); j = m2.end()
        elif e[k:k+1] == '[':
            d = 1; kk = k + 1
            while kk < len(e) and d:
                d += (e[kk] == '[') - (e[kk] == ']'); kk += 1
            inner = e[k+1:kk-1].strip()
            elems.append('[' + (inner if re.fullmatch(r'-?\d+|0x[0-9a-fA-F]+', inner) else '') + ']'); ops.append('[')
            idx_exprs.append(inner); j = kk
        else:
            break
    return elems, ops, j, idx_exprs

def split_args(s):
    out = []; d = 0; cur = ''
    for ch in s:
        if ch in '([': d += 1
        elif ch in ')]': d -= 1
        if ch == ',' and d == 0:
            out.append(cur); cur = ''
        else: cur += ch
    if cur.strip(): out.append(cur)
    return out

def canon_elem(x):
    if x.startswith('['): return x
    return UNION.get(x, x)
def finish_unions():
    for n in list(UF):
        UNION[n] = ufind(n)
    for n in list(UF.values()):
        UNION[n] = ufind(n)

def resolve(elems, ops, R, deref_first=False):
    """returns list of (path tuple) after alias resolution; path elements canonical; also list of pointer-read prefixes"""
    root = elems[0]
    res = []
    rest = list(zip(elems[1:], ops[1:]))
    if root in R.bind:
        for kind, tp in R.bind[root]:
            p = list(tp)
            if kind == 'ref':
                p += [canon_elem(x) for x, o in rest]
            else:
                # pointer to tp: root-> f ; root[k] ; *root
                if rest and rest[0][1] == '[':
                    if kind == 'decay':
                        p += [rest[0][0]]
                    else:
                        p += ['[]']
                    p += [canon_elem(x) for x, o in rest[1:]]
                else:
                    p += [canon_elem(x) for x, o in rest]
            if deref_first and kind == 'ptr' and not rest: pass
            res.append(tuple(p))
        # pointer variable itself is read when dereferenced: reported separately
        return res
    # unresolved
    if deref_first:
        return [('*' + root,) + tuple(canon_elem(x) for x, o in rest)]
    # unresolved pointer deref: path stays rooted at name (members alias by name)
    return [(root,) + tuple(canon_elem(x) for x, o in rest)]

def analyse(stmt, R):
    """compute Info for one statement"""
    inf = Info()
    s = stmt.strip()
    if s in ('{', '}'): return inf
    s = clean(s)
    # declaration?
    base = re.sub(r'^(?:else\s+)+', '', s)
    first = IDENT.match(base)
    if first and first.group(0) not in ('return','if','while','for','switch','case','else','goto','delete','new','sizeof') :
        dm = DECL.match(base)
        if dm and dm.group(1) not in KEYWORDS - {'int','float','short','char','long','double','unsigned','signed','const','bool','void','struct','static'}:
            name = dm.group(3)
            if dm.group(1) not in ('return',) and not (dm.group(2).strip() == '' and dm.group(1) in ('goto',)):
                inf.locals_decl.add(name)
                inf.writes.add((name,))
                rhs = base[dm.end():] if dm.group(5).startswith('=') else ''
                expr(rhs, R, inf)
                return inf
    expr(base, R, inf)
    return inf

ASSIGN = re.compile(r'(?<![=!<>+\-*/%&|^])(?:=|\+=|-=|\*=|/=|%=|&=|\|=|\^=|<<=|>>=)(?!=)')
def expr(e, R, inf):
    n = len(e); i = 0
    while i < n:
        c = e[i]
        if c.isalpha() or c == '_':
            if i > 0 and (e[i-1].isalnum() or e[i-1] == '_'):
                while i < n and (e[i].isalnum() or e[i] == '_'): i += 1
                continue
            m = IDENT.match(e, i)
            if m.group(0) in KEYWORDS:
                i = m.end(); continue
            # preceded by & (address-of) / * (deref)?
            pre = e[:i].rstrip()
            addr = pre.endswith('&') and not pre.endswith('&&') and (len(pre) < 2 or not (pre[-2].isalnum() or pre[-2] in '_)]'))
            deref = pre.endswith('*') and (len(pre) < 2 or not (pre[-2].isalnum() or pre[-2] in '_)]'))
            elems, ops, j, idx = parse_chain(e, i)
            for ie in idx: expr(ie, R, inf)
            rest = e[j:].lstrip()
            # call?
            if rest.startswith('(') and not (len(elems) == 1 and False):
                d = 0; k = j + (len(e[j:]) - len(rest))
                st = k
                while k < n:
                    d += (e[k] == '(') - (e[k] == ')'); k += 1
                    if d == 0: break
                args = e[st+1:k-1]
                inf.calls = True
                recv = elems[:-1]
                if recv:
                    for p in resolve(recv, ops[:-1], R):
                        inf.callw.add(p); inf.reads.add(p)
                else:
                    pass
                for a in split_args(args):
                    a = a.strip()
                    am = re.match(r'^&\s*\(?\s*([A-Za-z_].*?)\)?$', a)
                    if am and not a.startswith('&&'):
                        sub = Info(); expr(am.group(1), R, sub)
                        for p in list(sub.reads): inf.callw.add(p)
                    mm = IDENT.fullmatch(a)
                    if mm and mm.group(0) in R.bind:
                        for kind, tp in R.bind[mm.group(0)]:
                            inf.callw.add(tuple(tp))
                    elif re.match(r'^[A-Za-z_][\w.\[\]>-]*$', a) and ('.' in a or '->' in a):
                        sub = Info(); expr(a, R, sub)
                        for p in list(sub.reads): inf.callw.add(p)
                    expr(a, R, inf)
                i = k
                continue
            # assignment / ++ / --
            iswrite = False; compound = False
            if rest.startswith('++') or rest.startswith('--'):
                iswrite = True; compound = True
            elif pre.endswith('++') or pre.endswith('--'):
                iswrite = True; compound = True
            else:
                am = ASSIGN.match(rest)
                if am:
                    iswrite = True; compound = am.group(0) != '='
            paths = resolve(elems, ops, R, deref_first=deref)
            if addr:
                for p in paths: inf.reads.add(p)   # address taken: counted via call args
            else:
                for p in paths:
                    if iswrite: inf.writes.add(p)
                    if (not iswrite) or compound: inf.reads.add(p)
                # indexing / arrow: the base pointer value is read
                for q in range(1, len(elems)):
                    if ops[q] in ('->', '['):
                        for p in resolve(elems[:q], ops[:q], R):
                            inf.preads.add(p)
                # a bound pointer dereferenced: its own variable read
                if elems[0] in R.bind and len(elems) > 1 and ops[1] in ('->',):
                    inf.reads.add((elems[0],))
            i = j
            continue
        elif c == '*' and (not e[:i].rstrip() or e[:i].rstrip()[-1] in '=(,+-*/!<>&|?:'):
            # deref of parenthesised expression: *( p + n ) -> first chain in it
            k = i + 1
            while k < n and e[k] == ' ': k += 1
            if k < n and e[k] == '(':
                d = 0; kk = k
                while kk < n:
                    d += (e[kk] == '(') - (e[kk] == ')'); kk += 1
                    if d == 0: break
                inner = e[k+1:kk-1]
                m = IDENT.search(inner)
                if m and m.group(0) not in KEYWORDS:
                    elems, ops, jj, idx = parse_chain(inner, m.start())
                    rest = e[kk:].lstrip()
                    isw = bool(ASSIGN.match(rest)) or rest.startswith('++') or rest.startswith('--')
                    for p in resolve(elems[:1], ops[:1], R, deref_first=True):
                        if isw: inf.writes.add(p)
                        inf.reads.add(p)
                    # second chain in inner (e.g. p + q): read
                    expr(inner, R, inf)
                    i = kk; continue
            i += 1
        else:
            i += 1

def build_resolver(stmts):
    R = Resolver()
    # first pass: declarations of locals and bindings
    for s in stmts:
        s2 = clean(s)
        s2 = re.sub(r'^(?:else\s+)+', '', s2)
        dm = DECL.match(s2) if not re.match(r'(?:return|if|while|for|switch|case|goto|delete|else)\b', s2) else None
        name = rhs = None; kindp = None
        if dm and dm.group(1) not in (KEYWORDS - {'int','float','short','char','long','double','unsigned','signed','const','bool','void','struct','static'}):
            name = dm.group(3); R.locals.add(name)
            isref = '&' in dm.group(2); isptr = '*' in dm.group(2)
            if dm.group(5).startswith('='):
                rhs = s2[dm.end():].strip()
                kindp = 'ref' if isref else 'ptr'
        else:
            mm = re.match(r'^\(?\s*([A-Za-z_]\w*)\s*=(?!=)\s*(.*)$', s2)
            if mm and mm.group(1) not in KEYWORDS:
                name, rhs = mm.group(1), mm.group(2).strip(); kindp = 'ptr'
        if name and rhs is not None:
            rhs = clean(rhs).strip()
            while rhs.startswith('(') and rhs.endswith(')') and IDENT.match(rhs[1:].lstrip() or ' '):
                rhs = rhs[1:-1].strip()
            m = re.match(r'^&\s*([A-Za-z_][\w\[\]\.\s>-]*)$', rhs)
            if m and kindp != 'ref':
                R.bind.setdefault(name, []).append(('ptr', m.group(1)))
            elif kindp == 'ref':
                m = re.match(r'^([A-Za-z_][\w\[\]\.\s>-]*)$', rhs)
                if m: R.bind.setdefault(name, []).append(('ref', m.group(1)))
            else:
                m = re.match(r'^([A-Za-z_][\w\[\]\.\s>-]*)$', rhs)
                if m and (m.group(1) in R.bind or '.' in m.group(1) or '->' in m.group(1)):
                    R.bind.setdefault(name, []).append(('decay', m.group(1)))
    # convert target strings to paths (resolving transitively once)
    nb = {}
    for name, lst in R.bind.items():
        out = []
        for kind, ts in lst:
            e = clean(ts)
            if not IDENT.match(e): continue
            elems, ops, j, idx = parse_chain(e, IDENT.match(e).start())
            if elems[0] in R.bind and elems[0] != name:
                # chain through another binding: resolve with current partial table
                tmp = Resolver(); tmp.bind = {k: [(kk, tuple(canon_path(vv))) if isinstance(vv, str) else (kk, vv) for kk, vv in v] for k, v in R.bind.items() if isinstance(v[0][1], tuple)}
            path = tuple(canon_elem(x) for x in elems)
            out.append((kind, path))
        if out: nb[name] = out
    # second hop: targets rooted in other bound names
    for _ in range(2):
        for name, lst in list(nb.items()):
            new = []
            for kind, path in lst:
                root = path[0]
                if root in nb and root != name:
                    for k2, p2 in nb[root]:
                        new.append((kind, tuple(p2) + path[1:]))
                else:
                    new.append((kind, path))
            nb[name] = new
    R.bind = nb
    return R

def canon_path(x): return ()

# ---------------------------------------------------------------- dependency test
def elem_eq(a, b):
    if a == b: return True
    if a.startswith('[') and b.startswith('['):
        return a == '[]' or b == '[]'
    return False

def alias(p, q):
    n = min(len(p), len(q))
    for k in range(n):
        if not elem_eq(p[k], q[k]): return False
    return True

def roots(ps): return {p[0].lstrip('*') for p in ps}

def conflict(A, B, R):
    """return a reason string or None. A,B are Info."""
    for wa, other in ((A.writes, B), (B.writes, A)):
        pass
    def hit(W, Rr, label):
        for w in W:
            for r in Rr:
                if alias(w, r): return '%s %s ~ %s' % (label, '.'.join(w), '.'.join(r))
        return None
    Aall = A.reads | A.writes; Ball = B.reads | B.writes
    # drop local scalar noise? keep: locals matter too
    r = hit(A.writes, Ball, 'W(A)')
    if r: return 1, r
    r = hit(B.writes, Aall, 'W(B)')
    if r: return 1, r
    for W, X, lab in ((A.writes, B.preads, 'W(A)~pread'), (B.writes, A.preads, 'W(B)~pread')):
        for w in W:
            for r in X:
                if alias(w, r) and len(w) <= len(r): return 1, '%s %s ~ %s' % (lab, '.'.join(w), '.'.join(r))
    r = hit(A.callw, Ball, 'CALLW(A)')
    if r: return 2, r
    r = hit(B.callw, Aall, 'CALLW(B)')
    if r: return 2, r
    return None

def nonlocal_read(inf, R):
    for p in inf.reads:
        if p[0].lstrip('*') not in R.locals: return True
    return False

# ---------------------------------------------------------------- main per function
def check_function(old, new, maxpairs=300000):
    so, oo, bo = statements(old); sn, on, bn = statements(new)
    def keyed(sts):
        cnt = {}; out = []
        for k, (s, par) in enumerate(sts):
            c = cnt.get(s, 0); cnt[s] = c + 1
            out.append(((s, c), par))
        return out
    ko = keyed(so); kn = keyed(sn)
    # members of the block each header opens (indexes), per version
    def members(keys, opens, bpar):
        res = {}
        for hi, blk in opens.items():
            mem = []
            for j, (k, par) in enumerate(keys):
                p = par
                while p is not None:
                    if p == blk: mem.append(k); break
                    p = bpar.get(p)
            res[keys[hi][0]] = mem
        return res
    memo = members(ko, oo, bo); memn = members(kn, on, bn)
    po = {k: i for i, (k, _) in enumerate(ko)}
    pn = {k: i for i, (k, _) in enumerate(kn)}
    paro = dict(ko); parn = dict(kn)
    import collections as _c
    cto = _c.Counter(k[0] for k, _ in ko); ctn = _c.Counter(k[0] for k, _ in kn)
    common = [k for k, _ in ko if k in pn and cto[k[0]] == ctn[k[0]]]
    if len(common) < 2: return []
    seq = [pn[k] for k in common]
    if seq == sorted(seq): return []
    R = build_resolver([x for x, _ in sn + so])   # bindings from both versions (flow-insensitive)
    infos = {}
    def info(k):
        if k not in infos:
            i0 = analyse(k[0], R)
            mem = set(memo.get(k, [])) | set(memn.get(k, []))
            if mem:
                i1 = Info()
                for f in ('preads', 'reads', 'writes', 'callw'):
                    getattr(i1, f).update(getattr(i0, f))
                i1.calls = i0.calls
                for m in mem:
                    im = analyse(m[0], R)
                    for f in ('preads', 'reads', 'writes', 'callw'):
                        getattr(i1, f).update(getattr(im, f))
                    i1.calls = i1.calls or im.calls
                i0 = i1
            infos[k] = i0
        return infos[k]
    flagged = []
    n = len(common); cntp = 0
    for a in range(n):
        for b in range(a + 1, n):
            if seq[a] > seq[b]:      # common[a] was before common[b] in old, after in new
                cntp += 1
                if cntp > maxpairs: return flagged
                if common[a][0] in ('else', 'do') or common[b][0] in ('else', 'do'): continue
                A = info(common[a]); B = info(common[b])
                c = conflict(A, B, R)
                tier = None; why = None
                if c: tier, why = c
                else:
                    if (A.calls and nonlocal_read(B, R)) or (B.calls and nonlocal_read(A, R)):
                        tier, why = 3, 'call vs non-local read'
                if tier:
                    so_ = paro[common[a]] == paro[common[b]]; sn_ = parn[common[a]] == parn[common[b]]
                    if not (so_ and sn_):
                        if not (so_ or sn_): continue
                        tier += 10
                    flagged.append({'tier': tier, 'why': why, 'first_old': common[a][0], 'second_old': common[b][0],
                                    'occ': (common[a][1], common[b][1])})
    return flagged

def main():
    args = sys.argv[1:]
    only = None; outf = sys.stdout
    if '--only' in args: only = args[args.index('--only')+1].split(',')
    if '--out' in args: outf = open(args[args.index('--out')+1], 'w')
    # unions from HEAD headers
    files = sh('git', 'ls-files', 'src').split()
    load_unions([sh('git', 'show', 'HEAD:' + f) for f in files if f.endswith(('.h', '.hpp'))])
    finish_unions()
    commits = sh('git', 'log', '--reverse', '--format=%H', 'main', '--', 'src').split()
    nflag = 0
    for c in commits:
        if only and not any(c.startswith(o) for o in only): continue
        par = sh('git', 'rev-parse', c + '^').strip()
        names = sh('git', 'diff', '--name-only', '--diff-filter=M', par, c, '--', 'src').split()
        for f in names:
            if not f.endswith(('.c', '.cpp', '.cc')): continue
            old = split_functions(sh('git', 'show', par + ':' + f))
            new = split_functions(sh('git', 'show', c + ':' + f))
            for addr, nb in new.items():
                ob = old.get(addr)
                if ob is None or ob == nb: continue
                for fl in check_function(ob, nb):
                    fl.update({'commit': c[:8], 'file': f, 'addr': addr})
                    outf.write(json.dumps(fl) + '\n'); nflag += 1
        outf.flush()
    print('flagged', nflag, file=sys.stderr)

if __name__ == '__main__':
    main()
