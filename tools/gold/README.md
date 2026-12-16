# Unreal Gold layout tools

Compare Unreal Gold 226 packages with UT's and regenerate `Source/Engine/Src/UnGoldLayouts.inc`.
They take the folder of a `ue1pkg.py` package reader as first argument (tib-kpl/Unreal-Android `tools/`).

- `layoutdiff.py <tools> <gold System> <ut System> Core Engine IpDrv Fire`: native classes whose script layout differs.
- `genlayouts.py <tools> <gold Engine.u> Source/Engine/Inc > Source/Engine/Src/UnGoldLayouts.inc`: name-based layout tables.
- `sigcompare.py <tools> <gold System> <ut System>`: native and event signatures that differ.
- `missingevents.py <tools> <gold System> Source`: script events the C++ calls that Gold lacks.
