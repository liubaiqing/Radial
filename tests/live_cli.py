"""通过本地命令行协议验收迹线 Trace 的桌面构建。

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

PIPE = "Trace.IntegrationTest"


def command(op, **fields):
    reply = send(dict(op=op, **fields), pipe_name=PIPE)
    return reply


def need(op, **fields):
    reply = command(op, **fields)
    assert reply.get("ok"), (op, reply)
    return reply


def main():
    exe = Path(os.environ["TRACE_TEST_EXE"]).resolve() if os.environ.get("TRACE_TEST_EXE") else ROOT / "build/ninja/Trace.exe"
    if not exe.exists():
        exe = ROOT / "release/Trace.exe"
    with tempfile.TemporaryDirectory() as temp:
        base = Path(temp)
        env = dict(os.environ, SCISKETCH_DATA_DIR=temp, SCISKETCH_PIPE=PIPE)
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
            assert info["application"] == "迹线 Trace"
            catalog = info["categories"]
            names = [name for group in catalog.values() for name in group]
            assert len(names) == len(set(names)), "元件名重复"
            print(f"help: {len(names)} 个母版 / {len(catalog)} 个分类 / {len(info['common'])} 个常用")

            need("new")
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

            project = base / "project.trace"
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
