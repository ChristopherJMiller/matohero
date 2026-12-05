#!/usr/bin/env python3
"""Fixes to reccmp's matching, applied at run time (we don't edit the installed package).

install() replaces reccmp.compare.core.match_static_variables. Every tool that pairs variables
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


def install():
    """Idempotent."""
    global _installed
    if _installed:
        return
    import reccmp.compare.core as core
    core.match_static_variables = match_static_variables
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
