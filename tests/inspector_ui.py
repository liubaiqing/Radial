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


def check_graphics(folder):
    for a in (0,1):
        for b in (0,1):
            need("new")
            for name,tip,outer in (("a",a,[0,0]),("b",b,[50,40])):
                points=[[50,0],outer]
                need("add",id=name,type="path",x=0,y=0,points=points[::-1] if tip else points)
            need("path.join",id="a",node=a,otherId="b",otherNode=b)
            assert need("info")["count"]==1
            assert len(need("get",id="a")["item"]["edges"])==2
            need("undo")
            assert need("info")["count"]==2
            need("redo")
            assert need("info")["count"]==1
    print("PASS four endpoint orientations with undo and redo")
    need("new")
    shapes="标准圆形 普通长方形 标准正方形 普通三角形 标准等边三角形 标准直角三角形 平行四边形 菱形 梯形 标准直角梯形 标准正多边形".split()
    for i,shape in enumerate(shapes):
        need("add",type=shape,id=f"shape{i}",x=200*(i%4),y=200*(i//4),**({"sides":7} if i==10 else {}))
    for i,form in enumerate(("quadratic","cubic","spline","arc")):
        need("add",type="curve",form=form,x=i*200,y=660,points=[[0,0],[30,20],[60,0],[80,-20],[100,0]])
    need("add",type="三棱镜",x=630,y=440)
    need("part",id="shape1",edge=0,fields={"width":12,"stroke":"#af1122"})
    need("part",id="shape1",edge=1,fields={"width":6,"stroke":"#1144af"})
    need("select",ids=["shape2","shape5","shape10"])
    need("stroke",fields={"pattern":"dash"})
    project=folder/"matrix.trace"
    need("save",path=str(project))
    for name in ("before","after"):
        if name=="after":
            need("new")
            need("open",path=str(project))
        assert need("info")["count"]==16
        for shape in ("shape2","shape5","shape10"):
            assert need("get",id=shape)["item"]["lineStyle"]["fitDashCorners"]
        for fmt in ("svg","pdf","png"):
            out=folder/f"{name}.{fmt}"
            need("export",path=str(out),transparent=True)
            assert out.stat().st_size>200
    with Image.open(folder/"before.png") as a, Image.open(folder/"after.png") as b:
        assert a.size==b.size and a.tobytes()==b.tobytes()
    print("PASS 11 math shapes, 4 curves, prism, mixed edges and round-trip PNG pixels")


def check(folder):
    check_graphics(folder)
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
