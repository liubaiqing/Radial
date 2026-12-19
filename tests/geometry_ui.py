"""Use the isolated desktop protocol to exercise geometry menus and canvas placement."""
import os
import subprocess
import tempfile
import time
from pathlib import Path

from live_cli import command, need, PIPE, ROOT


def control(name, visible=True):
    previous = None
    for _ in range(50):
        controls = need("ui", action="inspect")["controls"]
        match = next((item for item in controls if item["name"] == name), None)
        if not visible and not match:
            return None
        # Popup positioning and polish can occur after the first inspect.
        if visible and match:
            point = (match["x"], match["y"])
            if point == previous:
                return match
            previous = point
        else:
            previous = None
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
    click("arrayEven")
    click("arrayPickCenter")
    need("ui",action="click",x=ox-220,y=oy+100)
    control("arrayMode-1")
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
    for i,x in enumerate([0,20,100]):
        need("add",type="rect",id=f"r{i}",x=x,y=20*i,w=10,h=10)
    need("select",ids=["r0","r1","r2"])
    need("align",axis="spaceX")
    assert need("get",id="r1")["item"]["x"]==50
    need("undo")
    assert need("get",id="r1")["item"]["x"]==20
    need("select",ids=["r0","r1","r2"])
    need("flip",axis="vertical")
    flipped=need("get",id="r0")["item"]
    assert abs(flipped["y"]-50)<1e-6 and flipped["linear"][3]==-1
    need("new")
    need("add",type="path",id="line",x=0,y=0,points=[[0,0],[60,0],[100,20]])
    ox,oy=need("view", action="set",zoom=100,panX=0,panY=0,panel="closed",fineTune=True)["origin"]
    need("ui",action="click",button="right",x=ox+60,y=oy)
    click("contextRemoveNode")
    assert len(need("part",id="line",node=0)["part"]["nodes"])==2
    need("update",id="line",lineParameters={"length":120,"angle":90})
    tip=need("part",id="line",node=1)["part"]["nodes"][1]
    assert abs(tip[0])<1e-5 and abs(tip[1]+120)<1e-5,tip
    need("new")
    ox,oy=need("view",action="set",zoom=100,panX=0,panY=0,panel="closed",fineTune=False)["origin"]
    for i in range(2):
        need("add",type="rect",id=f"b{i}",x=-200+i*40,y=0,w=80,h=80,fill="#B9AEF1")
    need("select",ids=["b0","b1"])
    need("ui",action="click",button="right",x=ox-180,y=oy+20)
    click("contextBooleanMenuEntry")
    target=control("boolean-union")
    before=need("list")
    need("ui",action="hover",x=target["x"],y=target["y"])
    assert need("list")["items"]==before["items"]
    click("boolean-union")
    assert need("info")["count"]==1
    need("undo")
    assert need("info")["count"]==2
    need("new")
    need("add",type="rect",id="plain",width=0,fill="#eeeeff")
    need("view",action="set",panel="style")
    assert not need("selection")["selection"]["hasStroke"]
    control("propertyStrokeSelector",False)
    need("update",id="plain",width=2)
    control("propertyStrokeSelector")
    need("add",type="text",id="caption",text="Radial",bold=True,spacing=2.5,objectOpacity=.45)
    assert not command("update",id="caption",objectOpacity=1.5)["ok"]
    with tempfile.TemporaryDirectory() as folder:
        target=str(Path(folder)/"style.trace")
        need("save",path=target)
        need("new")
        need("open",path=target)
        caption=need("get",id="caption")["item"]
        assert caption["bold"] and caption["spacing"]==2.5 and caption["objectOpacity"]==.45
    need("new")
    for i in range(2):
        need("add",type="rect",id=f"f{i}",x=80*i,y=20*i,w=40,h=30,fill="#123456")
    need("update",id="f0",cornerRadius=6,fillOpacity=0)
    need("select",ids=["f0"])
    style=need("selection")["selection"]
    assert style["hasFill"] and style["fillOpacity"]==0 and style["cornerRadius"]==6,style
    need("select",ids=["f0","f1"])
    capabilities=need("selection")["selection"]
    assert capabilities["canAlign"] and capabilities["canGroup"] and capabilities["canDivide"]
    assert not capabilities["canDistribute"] and capabilities["distributeIssue"]
    assert not command("align",axis="spaceX")["ok"]
    assert capabilities["alignmentReference"]=="selection"
    before=capabilities["frame"]
    need("selection.update",fields={"frame":{"w":before["w"]*2,"lockRatio":True}})
    after=need("selection")["selection"]["frame"]
    assert abs(after["h"]-2*before["h"])<1e-5,(before,after)
    need("undo")
    need("select",ids=["f1","f0"])
    need("align",axis="left",reference="last")
    assert abs(need("get",id="f1")["item"]["x"])<1e-5
    need("layers",action="flag",id="f0",flag="locked",value=True)
    need("layers",action="select",ids=["f0","f1"])
    locked=need("selection")
    assert not locked["ids"] and locked["selection"]["lockOwner"]=="f0",locked
    assert not command("selection.update",fields={"frame":{"x":42}})["ok"]
    need("layers",action="flag",id="f0",flag="locked",value=False)
    assert len(need("selection")["ids"])==2
    need("add",type="text",id="title",text="A\nBB",textAlign="right",lineHeight=1.5)
    title=need("get",id="title")["item"]
    assert title["lineHeight"]==1.5 and title["textAlign"]=="right"
    need("select",ids=["f0","f1"])
    need("group")
    grouped=need("selection")["selection"]
    assert grouped["canUngroup"] and not grouped["canGroup"] and not grouped["canBoolean"],grouped
    assert not grouped["canAlign"] and not command("align",axis="left")["ok"]
    need("ungroup")
    print("PASS array, library, distribution, flip, nodes, boolean undo, stroke visibility and style persistence")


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
