"""Exercise the installed desktop build through the public local CLI protocol."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def command(op, **fields):
    with open(r"\\.\pipe\SciSketch.IntegrationTest", "r+b", buffering=0) as pipe:
        pipe.write(json.dumps(dict(op=op, **fields)).encode() + b"\n")
        reply = json.loads(pipe.readline())
    assert reply["ok"], (op, reply)
    return reply


def main():
    with tempfile.TemporaryDirectory() as temp:
        base = Path(temp)
        env = dict(os.environ, QT_QPA_PLATFORM="offscreen", SCISKETCH_DATA_DIR=temp, SCISKETCH_PIPE="SciSketch.IntegrationTest")
        proc = subprocess.Popen([ROOT / "release/SciSketch.exe"], env=env)
        try:
            for _ in range(60):
                try:
                    command("help")
                    break
                except FileNotFoundError:
                    time.sleep(.05)
            cli=subprocess.run([ROOT/"release/node.exe",ROOT/"release/cli.cjs","help"],env=env,capture_output=True,timeout=5,check=True)
            assert json.loads(cli.stdout)["protocol"]==1
            catalog=command("help")["categories"]
            names=[name for group in catalog.values() for name in group]
            assert len(names)==len(set(names)) and len(catalog["电路"])==6
            command("batch",commands=[dict(op="add",type=name,x=(j%6)*190,y=(j//6)*140) for j,name in enumerate(names)])
            command("export",path=str(base/"catalog.svg"))
            assert len(command("list")["items"])==len(names)
            print(f"Verified {len(names)} catalog entries across {len(catalog)} categories")
            sample = ROOT / "examples/药材水分迁移.sci"
            command("open", path=str(sample))
            items = command("list")["items"]
            assert len(items) == len(json.loads(sample.read_text(encoding="utf8"))["items"])
            for ext in ("png", "jpg", "svg", "pdf"):
                path = base / ("sample." + ext)
                command("export", path=str(path))
                data = path.read_bytes()
                assert len(data) > 1500 and {"png":b"PNG","jpg":b"\xff\xd8","svg":b"<svg","pdf":b"%PDF"}[ext] in data[:500]
            command("add", type="text", id="test", text="中文")
            command("update", id="test", x=155, text="修订")
            command("undo")
            assert next(i for i in command("list")["items"] if i["id"]=="test")["text"]=="中文"
            command("redo")
            command("library.store", ids=["test"], name="标注")
            assert command("library.insert", name="标注")["ids"] != ["test"]
            command("artboard", name="A", rect=[0,0,320,180])
            command("export", path=str(base/"board.png"),scope="artboard",index=0)
            command("save",path=str(base/"test.sci"))
            command("remove",id="test")
            command("open",path=str(base/"test.sci"))
            assert next(i for i in command("list")["items"] if i["id"]=="test")["text"]=="修订"
            for example in (ROOT/"examples").glob("*.sci"):
                command("open",path=str(example))
                command("export",path=str(base/(example.stem+".svg")))
            bad = {"op":"batch","commands":[{"op":"add","id":"rollback","type":"text"},{"op":"update","id":"missing"}]}
            cli=subprocess.run([ROOT/"release/node.exe",ROOT/"release/cli.cjs"],input=json.dumps(bad).encode(),env=env,capture_output=True,timeout=5)
            assert cli.returncode==1 and json.loads(cli.stdout)["index"]==1
            assert not any(i["id"]=="rollback" for i in command("list")["items"])
            print("Passed live CLI edit, undo/redo, library, artboard, save/reopen and four exports.")
        finally:
            proc.terminate()
            proc.wait(5)


if __name__ == "__main__":
    main()
