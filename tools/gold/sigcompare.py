# usage: sigcompare.py <tools> <gold System> <ut System>: compare native and event signatures
import sys
sys.path.insert(0, sys.argv[1]); import ue1pkg
FUNC_Native, FUNC_Latent, FUNC_Event = 0x400, 0x8, 0x800
def load(d):
    out = {}
    for p in ["Core", "Engine", "IpDrv", "Fire"]:
        for cname, c in ue1pkg.describe(f"{d}/{p}.u")["classes"].items():
            for f in c["funcs"]:
                out[(cname.lower(), f["name"].lower())] = (cname, f)
    return out
g, u = load(sys.argv[2]), load(sys.argv[3])
nat = diff = 0
for k, (cname, gf) in sorted(g.items()):
    if k not in u: continue
    uf = u[k][1]
    if not (gf["flags"] & (FUNC_Native | FUNC_Event)) and not (uf["flags"] & (FUNC_Native | FUNC_Event)): continue
    nat += 1
    gp = [(n.lower(), t, fl & 0x80 | fl & 0x100 | fl & 0x10) for n, t, fl in gf["params"]]  # parm/outparm/optional
    up = [(n.lower(), t, fl & 0x80 | fl & 0x100 | fl & 0x10) for n, t, fl in uf["params"]]
    probs = []
    if [t for _, t, _ in gp] != [t for _, t, _ in up]: probs.append("param types %s vs UT %s" % ([t for _,t,_ in gp], [t for _,t,_ in up]))
    elif gp != up: probs.append("param names/flags differ")
    if gf["native"] != uf["native"]: probs.append("index %d vs %d" % (gf["native"], uf["native"]))
    for bit, name in ((FUNC_Native, "native"), (FUNC_Latent, "latent"), (FUNC_Event, "event")):
        if (gf["flags"] ^ uf["flags"]) & bit: probs.append("%s flag differs" % name)
    if probs:
        diff += 1; print("%s.%s: %s" % (cname, gf["name"], "; ".join(probs)))
print("compared %d native/event functions, %d differ" % (nat, diff))
