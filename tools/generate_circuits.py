"""Regenerate the embedded circuit paths using schemdraw==0.23."""
import json
import math
from pathlib import Path
import schemdraw
import schemdraw.elements as elements

symbols = {"电阻 IEC": elements.ResistorIEC, "电阻 IEEE": elements.ResistorIEEE,
           "电容": elements.Capacitor, "电池": elements.Battery,
           "二极管": elements.Diode, "接地": elements.Ground}
paths = {}
for name, constructor in symbols.items():
    symbol = schemdraw.Drawing().add(constructor())
    lines = []
    for segment in symbol.segments:
        line = []
        points = segment.path if hasattr(segment, "path") else [*segment.verts, segment.verts[0]]
        for point in points:
            x, y = symbol.transform.transform(point)
            if math.isfinite(x) and math.isfinite(y):
                line.append([round(x*28, 4), round(-y*28, 4)])
            elif line:
                lines.append(line)
                line = []
        if line:
            lines.append(line)
    paths[name] = lines
data = json.dumps(paths, ensure_ascii=False, separators=(",", ":"))
output = Path(__file__).resolve().parents[1] / "components/circuits.h"
output.write_text('#pragma once\nstatic constexpr char circuitData[] = R"JSON('+data+')JSON";\n', encoding="utf8")

