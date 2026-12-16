# usage: genlayouts.py <tools dir> <gold Engine.u> <engine Inc dir> > UnGoldLayouts.inc
import sys
sys.path.insert(0, sys.argv[1])
import ue1pkg
CLASSES = ["Actor", "Console", "GameInfo", "GameReplicationInfo", "HUD", "Inventory", "LevelInfo",
           "Mover", "Mutator", "NavigationPoint", "Pawn", "Player", "PlayerPawn", "PlayerReplicationInfo",
           "SavedMove", "StatLog", "Weapon", "ZoneInfo"]
UCLASSES = {"Console", "Player"}
ALIAS = {("Pawn", "VoiceType"): "VoiceTypeClass",
         ("Texture", "DecompMips"): "CompMips", ("Texture", "DecompFormat"): "CompFormat"}
# Script ints standing for a base-class vtable: offset of that base subobject.
VTABLE = {("Console", "vtblOut"): "FOutputDevice", ("Player", "vfOut"): "FOutputDevice", ("Player", "vfExec"): "FExec"}
pkg = ue1pkg.Package(sys.argv[2])
import glob, re
CPP = {}
for h in glob.glob(sys.argv[3] + "/*.h"):
    text = open(h, encoding="latin-1").read()
    for m in re.finditer(r"^class\s+(?:\w+_API\s+)?([AU]\w+)\s*:[^{;]*\{(.*?)^\};", text, re.S | re.M):
        names = CPP.setdefault(m.group(1), {})
        for line in m.group(2).splitlines():
            line = re.sub(r"//.*|GCC_\w+\(\d+\)", "", line).strip()
            mm = re.match(r"[\w:<>\s\*]+?\b(\w+)\s*(?::\s*\d+)?\s*(?:\[[^\]]*\])?\s*;$", line)
            if mm and "(" not in line:
                names[mm.group(1).lower()] = mm.group(1)
refs = {e["name"]: ref for ref, e in pkg.classes()}
print("// Generated from Unreal Gold 226 Engine.u: script members of the native")
print("// classes whose layout differs from UT, in script order.")
for name in CLASSES:
    cpp = ("U" if name in UCLASSES else "A") + name
    print("\nvoid GoldLayout%s()\n{" % name)
    for c in pkg.children(refs[name]):
        if c["type"] not in ue1pkg.PROPERTY_CLASSES:
            continue
        n, t = c["name"], c["type"]
        if (name, n) in VTABLE:
            base = VTABLE[(name, n)]
            print("\tappRegisterNativeLayout( %s::StaticClass(), TEXT(\"%s\"), TEXT(\"%s\"), (INT)((PTRINT)(%s*)(%s*)0x1000 - 0x1000), sizeof(void*), 1, 0 );" % (cpp, n, t, base, cpp))
        elif t == "BoolProperty":
            print("\tNATIVE_LAYOUT_BOOL(%s,%s)" % (cpp, CPP.get(cpp, {}).get(n.lower(), n)))
        elif (name, n) in ALIAS:
            print("\tNATIVE_LAYOUT_ALIAS(%s,%s,%s,%s)" % (cpp, ALIAS[(name, n)], n, t))
        else:
            m = CPP.get(cpp, {}).get(n.lower(), n)
            if m == n:
                print("\tNATIVE_LAYOUT_FIELD(%s,%s,%s)" % (cpp, n, t))
            else:
                print("\tNATIVE_LAYOUT_ALIAS(%s,%s,%s,%s)" % (cpp, m, n, t))
    print("}")
print("\nstatic void GoldLayouts()\n{")
for name in CLASSES:
    print("\tGoldLayout%s();" % name)
print("}")
