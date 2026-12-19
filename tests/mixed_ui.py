"""Verify selection appearance and per-field changes against an isolated desktop."""
import os
import subprocess
import tempfile
import time
from pathlib import Path

from live_cli import need, PIPE, ROOT


def check():
    need("new")
    for i in range(2):
        need("add", id=f"b{i}", type="rect", x=i*60, y=0, w=40, h=40,
             width=i+1, fill="#123456", fillOpacity=i)
        need("select", ids=[f"b{i}"])
        need("stroke", fields={"opacity":.25+i*.5, "cap":"round" if i else "butt",
                               "pattern":"dot" if i else "solid"})
    need("select", ids=["b0","b1"])
    def state():
        return need("selection")["selection"]
    initial=state()
    assert initial["mixedFillOpacity"] and not initial["mixedFill"],initial
    assert {"width","opacity","pattern","cap"} <= set(initial["mixedFields"]),initial
    assert not initial["mixedFields"].get("stroke")
    need("stroke", fields={"width":4})
    assert set(state()["mixedFields"])==set(initial["mixedFields"])-{"width"}
    need("selection.update",fields={"fillColor":"#ff8800"})
    for i in range(2):
        need("select", ids=[f"b{i}"])
        single=state()
        assert single["fillName"].endswith("ff8800") and single["fillOpacity"]==i,single
        assert single["outlineStyle"]["width"]==4 and single["outlineStyle"]["opacity"]==.25+i*.5
    need("part", id="b0",edge=0,fields={"width":7})
    need("select", ids=["b0"])
    assert set(state()["mixedFields"])=={"width"},state()
    print("PASS per-field mixed strokes and transparent fills")


if __name__ == "__main__":
    exe = Path(os.environ.get("TRACE_TEST_EXE", ROOT / "release/Radial.exe")).resolve()
    with tempfile.TemporaryDirectory() as base:
        env = dict(os.environ, SCISKETCH_PIPE=PIPE, SCISKETCH_DATA_DIR=base,
                   TRACE_SETTINGS_FILE=str(Path(base)/"preferences.ini"))
        proc = subprocess.Popen([str(exe)], env=env)
        try:
            for _ in range(100):
                try:
                    need("info")
                    break
                except OSError:
                    time.sleep(.1)
            check()
        finally:
            proc.terminate()
            proc.wait()
