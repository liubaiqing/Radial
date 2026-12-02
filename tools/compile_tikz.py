"""Compile TikZ pages and embed their paths in the offline Qt library."""
from pathlib import Path
import json, re, subprocess
import fitz
root=Path(__file__).resolve().parents[1]
source=root/"components/tikz/library.tex"
out=root/"build/tikz"
out.mkdir(parents=True,exist_ok=True)
subprocess.run(["pdflatex","-halt-on-error","-interaction=batchmode","-no-shell-escape","-output-directory="+str(out),str(source)],check=True)
entries=re.findall(r"^% component: (.+?) \| (.+)$",source.read_text("utf8"),re.M)
masters={}
def point(p):
    return [round(p.x-150,2),round(p.y-120,2)]
with fitz.open(out/"library.pdf") as pdf:
    assert len(entries)==len(pdf)==len(set(n for _,n in entries))
    for page,(group,name) in zip(pdf,entries):
        parts=[]
        for path in page.get_drawings():
            commands=[["F"]] if "f" in path["type"] else []
            previous=None
            for op,*args in path["items"]:
                if op=="re":
                    r=args[0]
                    commands.extend([["M",*point(r.tl)],["L",*point(r.tr)],["L",*point(r.br)],["L",*point(r.bl)],["Z"]])
                    previous=None
                    continue
                if op not in ("l","c"):
                    raise ValueError((name,op))
                if args[0]!=previous:
                    commands.append(["M",*point(args[0])])
                commands.append(["L" if op=="l" else "C",*[v for p in args[1:] for v in point(p)]])
                previous=args[-1]
            if path["closePath"]:
                commands.append(["Z"])
            parts.append(commands)
        assert parts,name
        masters[name]=dict(group=group,parts=parts)
data=json.dumps(masters,ensure_ascii=False,separators=(",",":"))
(root/"components/textbook_data.h").write_text('#pragma once\nstatic constexpr char textbookData[]=R"JSON('+data+')JSON";\n',encoding="utf8")
print(f"Compiled {len(masters)} TikZ masters")
