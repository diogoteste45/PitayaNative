"""Generate a public firmware 3.60 NID metadata index (no guest input)."""
import pathlib, re, sys, json
import yaml
root=pathlib.Path(sys.argv[1])
out=pathlib.Path(sys.argv[2])
entries={}
libraries={}
for path in sorted((root/"db/360").glob("*.yml")):
    doc=yaml.safe_load(path.read_text())
    if not isinstance(doc,dict): continue
    for module in doc.get("modules",{}).values():
        for lib, data in module.get("libraries",{}).items():
            if data.get("kernel",False): continue
            library=int(data["nid"])
            libraries.setdefault(library,set()).add(lib)
            for category in ("functions","variables"):
                for name, nid in (data.get(category) or {}).items():
                    if not isinstance(name,str) or not isinstance(nid,int): continue
                    entries.setdefault((library,nid),set()).add(name)
def q(s): return json.dumps(s,ensure_ascii=True)
out.parent.mkdir(parents=True,exist_ok=True)
with out.open("w") as f:
    f.write("// Public VitaSDK vita-headers firmware 3.60 metadata, MIT, Copyright 2017 vitasdk.\n")
    for (lib,nid),names in sorted(entries.items()):
        if len(names)!=1 or len(libraries[lib])!=1: continue
        f.write("{0x%08xu,0x%08xu,%s,%s},\n"%(lib,nid,q(next(iter(libraries[lib]))),q(next(iter(names)))))
if len(entries)<1000: raise SystemExit("NID database unexpectedly small")
print("Public NID metadata entries:",len(entries))
