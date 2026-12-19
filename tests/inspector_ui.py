"""Isolated appearance and group navigation checks, plus optional review images."""
import os
import subprocess
import tempfile
import time
from pathlib import Path

from PIL import Image
from geometry_ui import control, click
from live_cli import need, PIPE, ROOT
from theme_cli import THEMES


def check(folder):
    need("new")
    need("add",type="三棱镜",id="sample",x=-230,y=0,size=1)
    need("view",action="set",panel="style")
    original=need("selection")["selection"]
    assert original["symbolWidth"]>0 and original["symbolHeight"]>0
    control("symbolWidth")
    need("selection.update",fields={"size":2})
    assert abs(need("selection")["selection"]["symbolWidth"]-2*original["symbolWidth"])<1e-5
    need("new")
    for i in range(2):
        need("add",type="rect",id=f"q{i}",x=-220+60*i,y=0,w=100,h=70,width=i+1,fill="#d3c9f9")
    need("select",ids=["q0","q1"])
    need("view",action="set",panel="style")
    control("frame-w")
    samples=set()
    for theme in THEMES:
        need("settings",action="set",fields={"theme":theme})
        time.sleep(.12)
        path=folder/(theme+".png")
        result=need("snapshot",path=str(path))
        with Image.open(path) as shot:
            scale=result["pixelRatio"]
            region=shot.crop((shot.width-round(380*scale),round(116*scale),shot.width,shot.height-round(123*scale)))
            region.thumbnail((300,600))
            samples.add(region.tobytes())
            if os.environ.get("RADIAL_REVIEW"):
                region.save(ROOT/"build"/("inspector-"+theme+".png"))
    assert len(samples)==len(THEMES)
    need("group")
    control("showGroupMembers")
    click("showGroupMembers")
    control("layerRow-q0")
    need("new")
    need("add",type="ellipse",x=0,y=0,w=100,h=100,fill="#aaccdd")
    assert need("array",mode="linear",count=3,dx=20)["overlap"]
    need("undo")
    assert not need("array",mode="linear",count=3,dx=120)["overlap"]
    print("PASS component size, nine inspector surfaces, group navigation and overlap")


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
            check(Path(base))
        finally:
            proc.terminate()
            proc.wait()
