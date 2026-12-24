#!/usr/bin/env python3
r"""Fixes to reccmp's matching, applied at run time (we don't edit the installed package).

install() replaces reccmp.compare.core.match_static_variables (and wraps load_cvdump, below). Every tool that pairs variables
through reccmp calls it before Compare.from_target (tools/offsetmatch.py, globalcheck.py,
permscore.py, fgroup.py), and `tools/reccmp reccmp` runs reccmp through this file's launcher
(`python tools/reccmp_fixes.py reccmp ARGS`), so all see the same pairing.

The bug (reccmp e91a51bf, the commit pinned in requirements.txt): a `// GLOBAL:` marker inside a
function pairs with the PDB's static only when the parent function's `symbol` is a substring of
the recomp symbol. reccmp builds that symbol as `<var>___<name>` from the PDB's function name,
which is undecorated for C++ (`water_arc_insert___WaterArc::Process`), while the parent's symbol is
the decorated one copied over at match time (`?Process@WaterArc@@QAEHXZ`): never a substring. A C
`static` function has no symbol at all ("No function for static variable"). So only statics of
global C functions paired: 23 of the 55 here. The variable name was also tested as a substring.

This matcher takes the exact symbol `<var>___<function name>` (or with the function's symbol, or
`_<name>` for C), and pairs nothing when more than one unmatched recomp symbol fits (overloads),
logging it. Remove this file when upstream fixes match_static_variables.

ICF, a float constant sharing its address (2026-12-22): tools/build.py links /OPT:ICF, which also
folds identical read-only data, so one of our addresses can carry several PDB publics. reccmp keeps
one node per address (CvdumpAnalysis), whose type comes from whichever public set it last: at our
0x5fb8b8, `__real@00000000` (0.0f) shares four zero bytes with the CRT's `L"\0"` and four std int
constants, and the node came out a WIDECHAR, so every `fld [0.0f]` showed `L"\x00" (WIDECHAR)`
against the original's `0.0 (FLOAT)` (717 functions). install() also wraps load_cvdump: where an
address carries several publics and one is a float constant `__real@<hex>` (the compiler's name for
the constant whose bytes are <hex>), and our bytes at that address are exactly <hex>, the node is
that float constant, as it would be alone (type FLOAT, the size the symbol gives; reccmp then
names it by the value it reads from our bytes, like every float). Evidence: the `__real@` public at
the address, and the bytes read back equal to its hex. Honest because one address has one content:
the choice changes the text reccmp shows for the operand, never which bytes an instruction reads,
and a FLOAT name is the value of those bytes, so an operand compares equal only to an original
operand that reads a float constant of the same value. Under /OPT:NOICF the constant had its own
address and this very name. In our build every reference to 0x5fb8b8 outside the CRT is an x87
float operand (1924 of 1928); the other 4 are the CRT's (a_str, a_map, w_str, a_cmp: `push`/`mov`
of its string), library code that is not counted.

ICF, a function folded into another's body (2026-12-22): the fold leaves one body at one address
for several functions, and our PDB records each of them there (a public and, for a function we
compiled, an S_GPROC32 record, per folded copy). reccmp's node keeps one name per address, so a
marker that pairs by name or symbol (SYNTHETIC, TEMPLATE, LIBRARY: `Thing::~Thing`,
`??_Elogic_error@std@@UAEPAXI@Z`) failed when the kept name at its address was another
function's, and the function left the report (16 counted ones: Thing::~Thing, GUINamed's
destructors, LinkedList<Island>::AddHead/Remove, DynoMem<...>::operator delete, ...). install()
also wraps match_functions with a second pass (match_folded_aliases), run after reccmp's own
symbol and name passes: an original function still unmatched whose marker symbol is one of the
publics, or whose name one of the S_GPROC32 names, at one of our code addresses that carries
several, pairs with that address when (a) that symbol or name is at no other address of ours,
(b) the address is matched to nothing else, and (c) no other unmatched original function claims
it. reccmp then compares the two as any pair. Evidence: our own PDB places the function the marker
names at that address. Honest because /OPT:ICF folds only COMDATs whose bytes and fixups are
identical, so the code there is that function's own compiled code byte for byte, the code reccmp
compared at the copy's own address under /OPT:NOICF; the comparison itself is unchanged. One address
pairs with one original function: an original function whose copy ours folds into a body already
paired with another (an over-fold: the original kept two bodies) stays unpaired and is logged.
"""
import sys

_installed = False


def match_static_variables(db, report=None):
    from reccmp.compare import match_msvc as mm
    from reccmp.compare.event import ReccmpEvent
    from reccmp.types import EntityType, ImageId

    report = report or mm.reccmp_report_nop
    symbols = {}
    for recomp_ent in db.unmatched(ImageId.RECOMP):
        if recomp_ent.get("type") and recomp_ent.get("type") != EntityType.DATA:
            continue
        recomp_sym = recomp_ent.get("symbol")
        if not recomp_sym:
            continue
        assert recomp_ent.recomp_addr is not None
        symbols[recomp_ent.recomp_addr] = recomp_sym

    with db.batch() as batch:
        for variable_ent in db.unmatched(ImageId.ORIG):
            variable_addr = variable_ent.orig_addr
            assert variable_addr is not None
            if not variable_ent.get("static_var"):
                continue
            variable_name = variable_ent.get("name")
            if not variable_name:
                continue

            function_name = None
            function_symbol = None
            parent_addr = variable_ent.get("parent_function")
            if parent_addr:
                parent_ent = db.get(ImageId.ORIG, parent_addr)
                if parent_ent is not None:
                    function_name = parent_ent.get("name")
                    function_symbol = parent_ent.get("symbol")

            if function_symbol is None and function_name is None:
                report(
                    ReccmpEvent.NO_MATCH,
                    variable_addr,
                    msg=f"No function for static variable '{variable_name}'",
                )
                continue

            wanted = {
                f"{variable_name}___{f}"
                for f in (function_symbol, function_name, "_" + function_name if function_name else None)
                if f
            }
            found = [addr for addr, sym in symbols.items() if sym in wanted]
            if len(found) == 1:
                batch.match(variable_addr, found[0])
                del symbols[found[0]]
            elif found:
                report(
                    ReccmpEvent.AMBIGUOUS_MATCH,
                    variable_addr,
                    msg=f"Ambiguous match 0x{variable_addr:x} for static variable {variable_name} from function {function_name}: "
                    + ", ".join(f"'{symbols[a]}'" for a in found),
                )
            else:
                report(
                    ReccmpEvent.NO_MATCH,
                    variable_addr,
                    msg=f"Failed to match static variable {variable_name} from function {function_name} annotated with 0x{variable_addr:x}",
                )


def float_constant_nodes(cvdump_analysis, recomp_bin):
    """ICF: a node whose address several publics share, one of them a `__real@<hex>` float
    constant with our bytes equal to <hex>, becomes that float constant (see the module
    docstring). Returns [(address, symbol)] for the nodes changed."""
    from reccmp.cvdump.analysis import get_size_from_float_symbol
    from reccmp.types import EntityType

    publics = {}
    for pub in cvdump_analysis.parser.publics:
        publics.setdefault((pub.section, pub.offset), []).append(pub.name)
    changed = []
    for node in cvdump_analysis.nodes:
        names = publics.get((node.section, node.offset), [])
        if len(set(names)) < 2 or not recomp_bin.is_valid_section(node.section):
            continue
        floats = sorted({n for n in names if n.startswith("__real@") and "@" not in n[7:]
                         and get_size_from_float_symbol(n) is not None})
        if len(floats) != 1:
            continue
        symbol = floats[0]
        size = get_size_from_float_symbol(symbol)
        addr = recomp_bin.get_abs_addr(node.section, node.offset)
        if recomp_bin.read(addr, size) != bytes.fromhex(symbol[7:])[::-1]:
            continue
        node.decorated_name = symbol
        node.friendly_name = None
        node.node_type = EntityType.FLOAT
        node.confirmed_size = size
        changed.append((addr, symbol))
    return changed


def folded_names(cvdump_analysis, recomp_bin):
    """({public symbol: {address}}, {S_GPROC32/S_LPROC32 name: {address}}) over our code, and the
    set of code addresses that carry more than one function (a fold, or an alias such as a
    vector deleting destructor's ??_E beside its ??_G)."""
    symbols, names, at = {}, {}, {}
    for pub in cvdump_analysis.parser.publics:
        if recomp_bin.is_valid_section(pub.section):
            addr = recomp_bin.get_abs_addr(pub.section, pub.offset)
            symbols.setdefault(pub.name, set()).add(addr)
            at.setdefault(addr, set()).add(("public", pub.name))
    for sym in cvdump_analysis.parser.symbols:
        if sym.type in ("S_GPROC32", "S_LPROC32") and recomp_bin.is_valid_section(sym.section):
            addr = recomp_bin.get_abs_addr(sym.section, sym.offset)
            names.setdefault(sym.name, set()).add(addr)
            at.setdefault(addr, set()).add(("proc", sym.name))
    shared = {a for a, s in at.items()
              if len({n for k, n in s if k == "public"}) > 1 or len({n for k, n in s if k == "proc"}) > 1}
    return symbols, names, shared


_FOLDED = None  # folded_names() of the PDB load_cvdump last read


def load_cvdump(cvdump_analysis, db, recomp_bin):
    """reccmp's load_cvdump, after float_constant_nodes; keeps folded_names for match_functions."""
    global _FOLDED
    import logging
    from reccmp.compare import ingest
    for addr, symbol in float_constant_nodes(cvdump_analysis, recomp_bin):
        logging.getLogger(__name__).info("ICF: 0x%x is the float constant %s (with other names folded onto it)",
                                         addr, symbol)
    _FOLDED = (folded_names(cvdump_analysis, recomp_bin), recomp_bin)
    return ingest.load_cvdump(cvdump_analysis, db, recomp_bin)


def match_functions(db, report=None, *, truncate=False):
    """reccmp's match_functions, then match_folded_aliases."""
    from reccmp.compare import match_msvc as mm
    mm.match_functions(db, report or mm.reccmp_report_nop, truncate=truncate)
    if _FOLDED is not None:
        match_folded_aliases(db, *_FOLDED[0], recomp_bin=_FOLDED[1], truncate=truncate)


def match_folded_aliases(db, symbols, names, shared, recomp_bin, truncate=False):
    """The second pass for functions folded into another's body (module docstring): an unmatched
    original function whose marker symbol (else name) is, in our PDB, at exactly one code address
    carrying several functions, that no match holds and no other such function claims."""
    import logging
    from reccmp.types import EntityType, ImageId

    log = logging.getLogger(__name__)
    free = {ent.recomp_addr for ent in db.unmatched(ImageId.RECOMP)}
    code = [(r.addr, r.addr + r.size) for r in recomp_bin.get_code_regions()]
    cut = (lambda n: n[:255]) if truncate else (lambda n: n)
    if truncate:
        symbols = {cut(k): v for k, v in symbols.items()}
        names = {cut(k): v for k, v in names.items()}
    claims = {}
    for ent in db.unmatched(ImageId.ORIG):
        if ent.get("type") != EntityType.FUNCTION:
            continue
        symbol, name = ent.get("symbol"), ent.get("name")
        addrs = symbols.get(cut(symbol)) if symbol else names.get(cut(name)) if name else None
        if not addrs or len(addrs) != 1:
            continue
        addr = next(iter(addrs))
        if addr not in shared or not any(lo <= addr < hi for lo, hi in code):
            continue
        claims.setdefault(addr, []).append((ent.orig_addr, symbol or name))
    with db.batch() as batch:
        for addr, who in sorted(claims.items()):
            if len(who) > 1:
                log.warning("ICF: 0x%x is claimed by %s: not paired", addr,
                            ", ".join(f"0x{o:x} {n}" for o, n in who))
            elif addr not in free:
                log.warning("ICF: 0x%x %s is folded into 0x%x, which is paired with another function: not paired",
                            who[0][0], who[0][1], addr)
            else:
                log.info("ICF: 0x%x %s pairs with 0x%x, the body its copy was folded into", who[0][0], who[0][1], addr)
                batch.match(who[0][0], addr)


def install():
    """Idempotent."""
    global _installed
    if _installed:
        return
    import reccmp.compare.core as core
    core.match_static_variables = match_static_variables
    core.load_cvdump = load_cvdump
    core.match_functions = match_functions
    _installed = True


def main():
    """`reccmp_fixes.py TOOL ARGS`: run a reccmp tool (only `reccmp` is wired up) with the fixes."""
    tool = sys.argv[1]
    if tool != "reccmp":
        raise SystemExit(f"reccmp_fixes.py: unknown tool {tool}")
    install()
    sys.argv = ["reccmp-reccmp"] + sys.argv[2:]
    from reccmp.tools.asmcmp import main as asmcmp_main
    raise SystemExit(asmcmp_main())


if __name__ == "__main__":
    main()
