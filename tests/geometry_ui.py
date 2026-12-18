"""Use the isolated desktop protocol to exercise geometry menus and canvas placement."""
import os
import subprocess
import tempfile
import time
from pathlib import Path

from live_cli import need, PIPE, ROOT


def control(name, visible=True):
    for _ in range(50):
        controls = need("ui", action="inspect")["controls"]
        match = next((item for item in controls if item["name"] == name), None)
        if bool(match) == visible:
            return match
        time.sleep(.04)
    raise AssertionError((name, visible))


def click(name):
    item = control(name)
    need("ui", action="click", x=item["x"], y=item["y"])


def check():
    ox, oy = need("view", action="set", zoom=100, panX=0, panY=0, panel="closed", fineTune=False)["origin"]
    need("add", type="rect", id="test", x=-180, y=-50, w=90, h=100, fill="#B9AEF1")
    need("library", action="save", name="预览")
    need("ui", action="click", button="right", x=ox-150, y=oy)
    click("contextArray")
    click("arrayMode-1")
    control("degrees")
    need("ui", action="key", key="Esc")
    control("arrayMode-1", False)
    assert need("info")["count"] == 1
    need("ring", action="open", name="library", subject="我的")
    need("ring", action="pick", index=0)
    need("ui", action="hover", x=ox-440, y=oy+150)
    assert need("info")["count"] == 1
    need("ui", action="click", x=ox-440, y=oy+150)
    assert need("info")["count"] == 2
    need("ring", action="close")
    need("new")
    for i in range(2):
        need("add", type="path", id="p"+str(i), x=0, y=50*i, points=[[0, 0], [100-i*50, 0]])
    need("select", ids=["p0", "p1"])
    need("view", action="set", panel="style")
    click("constraint-equalLength")
    assert need("part", id="p1", node=1)["part"]["nodes"][1] == [100, 50]
    print("PASS array cancellation, custom library placement and constraint buttons")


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
