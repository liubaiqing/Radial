"""通过本地命令行协议验收Radial 的桌面构建。

用法：python tests/live_cli.py
会启动一个隔离窗口（独立管道名与数据目录），跑完断言后退出。
"""
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from pipe_client import send  # noqa: E402

PIPE = f"Trace.IntegrationTest.{os.getpid()}"


def command(op, **fields):
    reply = send(dict(op=op, **fields), pipe_name=PIPE)
    return reply


def need(op, **fields):
    reply = command(op, **fields)
    assert reply.get("ok"), (op, reply)
    return reply


def verify_migration(base):
    source = base / "legacy.trace"
    copy = base / "copy.radial"
    need("new")
    for i in range(2):
        need("add", id=f"line{i}", type="path", x=0, y=20*i, points=[[0, 0], [40, 0]])
    need("save", path=str(source))
    data = json.loads(source.read_bytes())
    data["boards"][0]["items"][1].update(constraintSource="line0", constraints=["equalLength"])
    raw = json.dumps(data).encode()
    source.write_bytes(raw)
    need("open", path=str(source))
    assert command("save", path=str(source))["code"] == "MIGRATION_REQUIRED"
    need("save", path=str(copy))
    assert source.read_bytes() == raw and b"constraintSource" not in copy.read_bytes()
    assert command("save", path=str(source), confirmMigration="true")["code"] == "MIGRATION_REQUIRED"
    need("save", path=str(source), confirmMigration=True)
    need("save", path=str(source))
    assert b"constraintSource" not in source.read_bytes()


def verify_library():
    need("new")
    need("add", id="source", type="path", x=0, y=0, points=[[0, 0], [25, 0]])

    def endpoint(item):
        return need("part", id=item, node=1)["part"]["nodes"][1]

    name = "跨工程测试线"
    need("select", id="source")
    need("library", action="save", name=name)
    need("new")
    assert name in need("library", action="list")["names"]
    first, = need("library", action="place", name=name, x=100, y=40)["ids"]
    need("part", id=first, node=1, fields={"x": 150, "y": 40})
    second, = need("library", action="place", name=name, x=100, y=40)["ids"]
    assert first != second and endpoint(second) == [112.5, 40]
    assert not command("library", action="delete", name=name)["ok"]
    assert name in need("library", action="list")["names"]
    need("library", action="delete", name=name, confirm=True)
    assert name not in need("library", action="list")["names"]
    assert not command("library", action="place", name=name, x=0, y=0)["ok"]
    assert need("info")["count"] == 2 and endpoint(first) == [150, 40]
    print("library: 跨工程元件独立性通过")


def main():
    exe = Path(os.environ["TRACE_TEST_EXE"]).resolve() if os.environ.get("TRACE_TEST_EXE") else ROOT / "build/ninja/Radial.exe"
    if not exe.exists():
        exe = ROOT / "release/Radial.exe"
    with tempfile.TemporaryDirectory() as temp:
        base = Path(temp)
        env = dict(os.environ, SCISKETCH_DATA_DIR=temp, SCISKETCH_PIPE=PIPE, TRACE_SETTINGS_FILE=str(base/"preferences.ini"))
        env.pop("TRACE_LOG", None)
        # 直接用 build/ninja 里的可执行文件时，需要 Qt 的运行时目录
        qt_bin = ROOT / "build/qt-sdk/6.8.3/mingw_64/bin"
        if qt_bin.exists():
            env["PATH"] = str(qt_bin) + os.pathsep + env.get("PATH", "")
        proc = subprocess.Popen([str(exe)], env=env)
        try:
            for _ in range(120):
                try:
                    info = command("help")
                    if info.get("ok"):
                        break
                except OSError:
                    pass
                time.sleep(0.25)
            else:
                raise SystemExit("窗口未在 30 秒内就绪")

            assert info["protocol"] == 2
            assert info["application"] == "Radial"
            assert set(info["operations"].split()) == set(info["usage"])
            catalog = info["categories"]
            names = [name for group in catalog.values() for name in group]
            assert len(names) == len(set(names)), "元件名重复"
            print(f"help: {len(names)} 个母版 / {len(catalog)} 个分类 / {len(info['common'])} 个常用")

            from architecture_cli import verify
            verify(need,command,base,PIPE)
            verify_migration(base)
            verify_library()
            need("new")
            def title_edit(text, end):
                controls = need("ui", action="inspect")["controls"]
                title = next(c for c in controls if c["name"]=="projectTitle")
                need("ui", action="double", x=title["x"], y=title["y"])
                assert any(c["name"]=="projectNameEditor" for c in need("ui",action="inspect")["controls"])
                need("ui",action="text",text=text)
                if end=="outside":
                    need("ui",action="click",x=410,y=340)
                else:
                    need("ui",action="key",key=end)

            title_edit("光谱草图", "Return")
            assert need("info")["name"]=="光谱草图"
            title_edit("丢弃", "Esc")
            assert need("info")["name"]=="光谱草图"
            title_edit("光谱二稿", "outside")
            assert need("info")["name"]=="光谱二稿"
            need("renameProject",name="  光谱实验  ")
            assert need("info")["dirty"] and not command("renameProject",name="  ")["ok"]
            project_path=str(base/"other.trace")
            need("save",path=project_path)
            need("new")
            need("open",path=project_path)
            assert need("info")["name"]=="光谱实验" and not need("info")["dirty"]
            assert not command("project",action="delete",path=project_path)["ok"]
            assert Path(project_path).exists()
            assert need("project",action="fileInfo",path=project_path)["file"]["exists"]
            assert need("project",action="destination",folder=temp,naming="project-board",format="svg")["destination"]["name"]=="光谱实验-画板1.svg"
            print("rename: 双击、Enter、Esc、失焦、工程名持久化、删除保护通过")

            need("artboard",action="add")
            assert not command("artboard",action="delete",index=1)["ok"]
            assert need("artboard",action="delete",index=1,confirm=True)["boardCount"]==1
            names=need("catalog")["subjects"]["数学"]
            assert len(names)==11
            for name in names:
                need("add",type=name,sides=7)
            assert need("list")["items"][-1]["sides"]==7
            assert not command("add",type="标准正多边形",sides=2)["ok"]
            assert not command("add",type="不存在的图形")["ok"]
            need("new")
            for form in ["quadratic","cubic","arc","spline"]:
                curve=need("add",type="curve",form=form,points=[[0,0],[30,20],[60,0],[80,-20],[100,0]])
                assert len(curve["item"]["edges"])==(2 if form in ["quadratic","arc"] else 4)
            assert not command("add",type="curve",form="arc",points=[[0,0],[1,0],[2,0]])["ok"]
            need("new")
            need("add",id="a",type="path",x=0,y=0,points=[[0,0],[50,0]])
            need("add",id="b",type="path",x=0,y=0,points=[[50,0],[50,40]])
            assert not command("path.join",id="a",node=0,otherId="b",otherNode=0)["ok"]
            assert need("info")["count"]==2
            need("path.join",id="a",node=1,otherId="b",otherNode=0)
            assert need("info")["count"]==1
            need("path.edit",id="a",action="insert",edge=0)
            need("path.join",id="a",node=0,otherId="a",otherNode=3)
            need("path.open",id="a",node=0)
            need("new")
            need("add",type="path",id="chain",x=0,y=0,points=[[0,0],[100,0]])
            assert not command("path.open",id="chain",node=0)["ok"]
            need("path.edit",id="chain",action="insert",edge=0,at=[27,2])
            assert abs(need("part",id="chain",node=1)["part"]["nodes"][1][0]-27)<1e-5
            need("path.open",id="chain",node=1)
            assert need("info")["count"]==2
            need("undo")
            assert need("info")["count"]==1
            need("new")
            for i in range(2):
                need("add",type="rect",id=f"box{i}",x=30*i,y=0,w=50,h=50)
            need("select",ids=["box0","box1"])
            need("boolean",mode="union")
            assert need("info")["count"]==1
            need("array",mode="linear",count=4,dx=90)
            assert need("info")["count"]==4
            need("undo")
            assert need("info")["count"]==1
            need("new")
            need("add",id="box",type="rect",x=10,y=20,w=60,h=40)
            need("stroke",fields={"width":3,"pattern":"dash","cap":"round","end":"triangle"})
            assert need("part",id="box",edge=0,fields={"width":5})["part"]["style"]["width"]==5
            assert need("part",id="box",edge=1)["part"]["style"]["width"]==3
            assert need("part",id="box",node=0,fields={"x":19,"y":31})["part"]["nodes"][0]==[19,31]
            assert not command("part",id="box",edge=90)["ok"]
            need("rotate",degrees=20)
            need("transform",matrix=[1,0,0,1,10,20])
            assert need("selection")["ids"]==["box"]
            assert not command("transform",matrix=[0,0,0,0,0,0])["ok"]
            need("layers",action="rename",id="box",name="试样")
            assert need("layers",action="flag",id="box",flag="locked",value=True)["layers"][0]["locked"]
            need("layers",action="flag",all=True,flag="locked",value=False)
            need("add",id="circle",type="标准圆形")
            need("layers",action="move",id="box",target="circle",placement="before")
            need("layers",action="select",ids=["box","circle"])
            need("group")
            group=next(row for row in need("layers")["layers"] if row["group"])
            need("layers",action="flag",id=group["id"],flag="expanded",value=False)
            need("layers",action="move",id="circle",placement="root")
            need("layers",action="delete",ids=["circle"])
            assert need("info")["count"]==1
            print("geometry: 11 种数学元件、四类曲线、节点、描边、变换和图层管理通过")

            need("new")
            assert need("view",action="set",zoom=200,panX=41,panY=38,panel="layers")["panel"]=="layers"
            assert need("view",action="center")["panX"]==0
            need("view",action="actual")
            assert not command("settings",fields={"snapTolerance":0})["ok"]
            assert "snap" in need("settings")["values"]
            assert need("shortcuts")["bindings"]
            assert need("ring",action="open",name="library",subject="数学")["opened"]
            need("ring",action="close")
            common=need("ring",action="open",name="library",subject="常用")
            entry=next(e for e in common["entries"] if e["action"]=="curve")
            assert len(need("ring",action="pick",index=entry["index"])["curves"])==4
            need("ring",action="curve",index=1)
            assert need("tool")["name"]=="cubic"
            need("ring",action="close")
            need("tool",action="set",name="line")
            need("ui",action="drag",x=360,y=350,x2=450,y2=460)
            need("tool",action="finish")
            assert need("info")["count"]==1
            shot=base/"window.png"
            assert need("snapshot",path=str(shot))["width"]>0 and shot.exists()
            assert not command("ui",action="click",x=-4,y=100)["ok"]
            print("workspace: 视图、偏好、快捷键、轮盘、窗口绘制与截图通过")
            need("new")
            for name in names:
                need("new")
                need("add",type=name,id="shape",x=0,y=0)
                assert need("selection")["selection"]["proportional"]==("标准" in name),name
                pieces=need("cut",x1=20,y1=-150,x2=20,y2=150)["ids"]
                for piece in pieces:
                    need("select",id=piece)
                    fragment=need("selection")["selection"]
                    assert not fragment["proportional"] and "标准" not in fragment["label"],name
            need("new")
            view=need("view",action="set",zoom=100,panX=0,panY=0,panel="closed",fineTune=False)
            ox,oy=view["origin"]
            need("add",type="rect",id="target",x=-100,y=-40,w=80,h=80)
            need("add",type="rect",id="locked",x=20,y=-40,w=80,h=80)
            need("layers",action="flag",id="locked",flag="locked",value=True)
            need("tool",action="set",name="cut")
            need("ui",action="click",x=ox,y=oy-100)
            need("ui",action="drag",x=ox-130,y=oy-60,x2=ox+130,y2=oy+60)
            assert need("info")["count"]==2 and need("tool")["name"]=="cut"
            need("ui",action="drag",x=ox-130,y=oy,x2=ox+130,y2=oy)
            assert need("info")["count"]==3 and need("tool")["name"]=="cut"
            need("undo")
            assert need("info")["count"]==2
            need("new")
            view=need("view",action="set",zoom=100,panX=0,panY=0,panel="closed",fineTune=False)
            ox,oy=view["origin"]
            need("tool",action="set",name="select")
            need("add",type="标准正方形",id="square",x=0,y=0)
            need("ui",action="drag",x=ox+101,y=oy+101,x2=ox+141,y2=oy+101)
            square=need("selection")["selection"]
            assert square["w"]>94 and abs(square["w"]-square["h"])<1e-6
            need("undo")
            need("select",id="square")
            piece=need("cut",x1=47,y1=-50,x2=47,y2=130)["ids"][0]
            # After cutting, the two inner handles are only 6 px apart. Drag the left one.
            neighbor=next(i for i in need("list")["items"] if i["id"]!=piece)
            need("ui",action="drag",x=ox+44,y=oy+47,x2=ox+19,y2=oy+47)
            assert need("selection")["ids"]==[piece]
            assert need("selection")["selection"]["w"]<35
            assert need("get",id=neighbor["id"])["item"]["x"]==neighbor["x"]
            assert "linear" not in need("get",id=neighbor["id"])["item"]
            need("undo")
            need("undo")
            need("redo")
            need("ui",action="drag",x=ox+72,y=oy+30,x2=ox+102,y2=oy+30)
            assert need("selection")["ids"]==[neighbor["id"]]
            assert need("get",id=piece)["item"]["x"]==-3
            need("undo")
            fragment_path=str(base/"fragment.trace")
            need("save",path=fragment_path)
            need("open",path=fragment_path)
            need("select",id=piece)
            view=need("view",action="set",zoom=100,panX=0,panY=0,panel="closed")
            ox,oy=view["origin"]
            before=need("selection")["selection"]
            need("ui",action="drag",x=ox+49,y=oy+47,x2=ox+84,y2=oy+47)
            after=need("selection")["selection"]
            assert after["w"]>before["w"]+25 and abs(after["h"]-before["h"])<1e-6,(before,after)
            need("update",id=piece,h=150,sceneDimensions=True)
            stretched=need("selection")["selection"]
            assert abs(stretched["w"]-after["w"])<1e-6 and abs(stretched["h"]-150)<0.1,stretched
            need("new")
            print("resize: 标准图形、菱形、切片重开后的外框和属性拉伸通过")
            need("add",type="ellipse",id="disc",x=0,y=0,w=100,h=100,fill="#6543dc")
            # The extension x+y=10 passes through the box but misses the circle.
            assert not command("cut",x1=10,y1=0,x2=0,y2=10)["ok"]
            assert not command("cut",x1=0,y1=0,x2=0,y2=100)["ok"]
            assert not command("cut",x1=50,y1=0,x2=50,y2=100,gap=-1)["ok"]
            assert not command("cut",x1=50,x2=50,y2=100)["ok"]
            assert need("info")["count"]==1
            result=need("cut",x1=0,y1=0,x2=100,y2=100)
            assert result["gap"]==6 and len(result["ids"])==2
            a,b=need("list")["items"]
            dx,dy=a["x"]-b["x"],a["y"]-b["y"]
            assert abs(dx+dy)<1e-6 and abs(dx*dx+dy*dy-36)<1e-6
            need("undo")
            assert len(need("list")["items"])==1 and not need("get",id="disc")["item"].get("clip")
            need("redo")
            assert len(need("list")["items"])==2
            need("new")
            need("add",type="rect",id="base",x=0,y=0,w=100,h=100,fill="#6543dc")
            need("add",type="rect",id="front",x=200,y=0,w=50,h=50)
            need("select",ids=["base","front"])
            need("group")
            group_id=need("layers")["layers"][0]["id"]
            need("ring",action="open",name="main")
            modes=need("ring",action="pick",index=5)["cuts"]
            assert [m["tool"] for m in modes]==["cutBordered","cut"]
            need("ring",action="cut",index=0)
            assert need("tool")["name"]=="cutBordered"
            need("ring",action="close")
            need("tool",action="set",name="select")
            assert not command("cut",x1=50,y1=0,x2=50,y2=100,bordered="false")["ok"]
            first=need("cut",x1=50,y1=0,x2=50,y2=100,bordered=True)
            assert all(need("get",id=piece)["item"]["cutBorders"] for piece in first["ids"])
            assert len(first["ids"])==2
            second=need("cut",x1=0,y1=50,x2=100,y2=50)
            assert len(second["ids"])==4
            cut_file=str(base/"cut.trace")
            need("save",path=cut_file)
            need("open",path=cut_file)
            assert all(len(need("get",id=piece)["item"]["cutBorders"])==1 for piece in second["ids"])
            rows=need("layers")["layers"]
            assert len(rows)==6 and rows[1]["id"]=="front"
            assert all(row["parent"]==group_id for row in rows[1:])
            import xml.etree.ElementTree as ET
            svg=base/"cut.svg"
            need("export",path=str(svg),transparent=True)
            root=ET.parse(svg).getroot()
            masks={n.attrib["id"] for n in root.findall(".//{*}clipPath")}
            assert len(masks)==4 and {n.attrib["clip-path"] for n in root.iter() if "clip-path" in n.attrib}=={
                f"url(#{name})" for name in masks}
            need("new")
            need("add",type="rect",id="base",x=0,y=0,w=100,h=100)
            need("add",type="rect",id="front",x=200,y=0,w=50,h=50)
            need("select",id="base")
            need("cut",x1=50,y1=0,x2=50,y2=100,gap=0)
            assert need("layers")["layers"][0]["id"]=="front"
            assert all(i["x"]==0 for i in need("list")["items"] if i["id"]!="front")
            need("new")
            for zoom in (100,400):
                need("add",type="rect",x=-40,y=-40,w=80,h=80,fill="#6543dc")
                view=need("view",action="set",zoom=zoom,panX=0,panY=0,panel="closed")
                x,y=view["origin"]
                need("tool",action="set",name="cut")
                need("ui",action="drag",x=x,y=y-100,x2=x,y2=y+100)
                a,b=need("list")["items"]
                assert abs(abs(a["x"]-b["x"])*zoom/100-6)<1e-6
                need("tool",action="cancel")
                need("new")
            print("cut: 擦边拒绝、斜切、零间距、图层顺序、撤销重做、100% 和 400% 拖动通过")
            prism = need("add", type="三棱镜", x=200, y=120, size=2.0)["id"]
            rect = need("add", type="rect", x=40, y=40, w=120, h=80)["id"]
            arrow = need("add", type="arrow", x=380, y=200, points=[[0, 0], [120, 40]])["id"]
            assert len(need("list")["items"]) == 3

            need("update", id=prism, x=260)
            assert need("get", id=prism)["item"]["x"] == 260

            need("select", ids=[prism])
            need("layer", mode="front")
            need("align", axis="left")
            need("copy", dx=10, dy=10)
            assert len(need("list")["items"]) == 4, "复制后应有 4 个对象"
            need("undo")
            assert len(need("list")["items"]) == 3, "撤销应回到 3 个对象"
            need("redo")
            assert len(need("list")["items"]) == 4, "重做应回到 4 个对象"

            need("select", ids=[arrow])
            cut = need("cut", x1=430, y1=120, x2=430, y2=320)
            assert cut["ok"]
            assert len(need("list")["items"]) == 5, "切割应把箭头换成两半"
            print("cut: 半平面分割成功")

            bad = command("batch", commands=[{"op": "add", "id": "rollback", "type": "text", "text": "x"},
                                             {"op": "update", "id": "missing"}])
            assert not bad["ok"] and bad.get("index") == 1, bad
            assert not any(i["id"] == "rollback" for i in need("list")["items"])
            print("batch: 失败整批回滚，index 正确")

            for ext in ("svg", "pdf", "png", "jpg"):
                path = base / f"board.{ext}"
                need("export", path=str(path), scope="all", dpi=144)
                data = path.read_bytes()
                marker = {"svg": b"<svg", "pdf": b"%PDF", "png": b"PNG", "jpg": b"\xff\xd8"}[ext]
                assert len(data) > 1200 and marker in data[:600], (ext, len(data))
            print("export: SVG / PDF / PNG / JPG 均可打开")

            project = base / "project.radial"
            need("save", path=str(project))
            count = len(need("list")["items"])
            need("new")
            assert len(need("list")["items"]) == 0
            need("open", path=str(project))
            assert len(need("list")["items"]) == count
            print(f"save/open: {count} 个对象往返一致")

            need("new")
            a = need("add", type="rect", w=40, h=30)["id"]
            b = need("add", type="ellipse", w=40, h=30)["id"]
            need("select", ids=[a, b])
            need("group")
            c = need("add", type="rect", x=30, w=60, h=20)["id"]
            need("select", ids=[a, b, c])
            need("group")
            need("copy")
            copied = [item for item in need("list")["items"] if item["selected"]]
            assert len(copied) == 3 and len({item["group"] for item in copied}) == 2
            hierarchy = base / "groups.trace"
            need("save", path=str(hierarchy))
            board = json.loads(hierarchy.read_text(encoding="utf-8"))["boards"][0]
            assert len(board["groups"]) == 4
            assert sum(bool(group["parent"]) for group in board["groups"].values()) == 2
            need("open", path=str(hierarchy))
            assert len(need("list")["items"]) == 6
            print("groups: 嵌套编组、复制和保存重开通过")

            examples = sorted((ROOT / "examples").glob("*.trace"))
            assert examples, "缺少示例工程"
            for example in examples:
                need("open", path=str(example))
                count = len(need("list")["items"])
                assert count > 0, example.name
                out = base / (example.stem + ".svg")
                need("export", path=str(out))
                assert out.stat().st_size > 800, example.name
            print(f"examples: {len(examples)} 份示例均可打开并导出")

            draft = Path(temp) / "draft.trace"
            time.sleep(1.2)
            assert draft.exists(), "草稿未自动落盘"
            print("draft: 变更后自动写入 draft.trace")

            print("PASS")
        finally:
            proc.terminate()
            try:
                proc.wait(5)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
