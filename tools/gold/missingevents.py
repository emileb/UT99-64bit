# usage: missingevents.py <tools dir> <gold System> <engine Source> : events C++ calls that Gold scripts lack
import sys, re, glob
sys.path.insert(0, sys.argv[1]); import ue1pkg
gold = {}
for p in ["Core", "Engine", "IpDrv", "Fire"]:
    gold.update(ue1pkg.describe(f"{sys.argv[2]}/{p}.u")["classes"])
def has(cls, fn):
    seen = set()
    while cls and cls in gold and cls not in seen:
        seen.add(cls)
        if any(f["name"].lower() == fn.lower() for f in gold[cls]["funcs"]): return True
        cls = gold[cls]["super"]
    return False
for h in glob.glob(sys.argv[3] + "/*/Inc/*.h"):
    cls = None; ev = None
    for ln, line in enumerate(open(h, encoding="latin-1")):
        m = re.match(r"\s*class\s+(?:\w+_API\s+)?[AU](\w+)\s*:", line)
        if m: cls = m.group(1)
        if " event" in line and "(" in line:
            head = line.split("(")[0].split()
            if head and head[-1].startswith("event"): ev = (" ".join(head[:-1]), head[-1][5:])
        m = re.search(r"FindFunctionChecked\((\w+)\)", line)
        if m and ev and cls in gold:
            fn = re.sub(r"^(ENGINE|NAME|IPDRV|CORE)_", "", m.group(1))
            if not has(cls, fn):
                print(f"{h.split('/Source/')[1]}:{ln+1}: {cls}::event{ev[1]} -> {fn} returns {ev[0]}")
            ev = None
