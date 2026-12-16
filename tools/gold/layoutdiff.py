# usage: layoutdiff.py <tools dir> <gold System> <ut System> pkg...
import sys
sys.path.insert(0, sys.argv[1])
import ue1pkg
gold, ut = sys.argv[2], sys.argv[3]
for p in sys.argv[4:]:
    try:
        g = ue1pkg.describe(f"{gold}/{p}.u")["classes"]; u = ue1pkg.describe(f"{ut}/{p}.u")["classes"]
    except FileNotFoundError:
        continue
    for name in sorted(g):
        if name not in u: continue
        gp = [(a, b, d) for a, b, d, _ in g[name]["props"]]
        up = [(a, b, d) for a, b, d, _ in u[name]["props"]]
        if gp == up: continue
        if up[:len(gp)] == gp:
            kind = "PREFIX (UT appends %d)" % (len(up) - len(gp))
        elif g[name]["super"] != u[name]["super"]:
            kind = "SUPER DIFFERS %s vs %s" % (g[name]["super"], u[name]["super"])
        else:
            kind = "REORDERED/CHANGED"
        gs, us = {x[0].lower(): x for x in gp}, {x[0].lower(): x for x in up}
        gonly = [f"{x[0]}:{x[1]}[{x[2]}]" for k, x in gs.items() if k not in us]
        typed = [f"{x[0]}: {us[k][1]}->{x[1]}" for k, x in gs.items() if k in us and (us[k][1], us[k][2]) != (x[1], x[2])]
        print(f"{p}.{name}: {kind}  gold={len(gp)} ut={len(up)}")
        if gonly: print("   gold-only:", ", ".join(gonly))
        if typed: print("   type change:", ", ".join(typed))
