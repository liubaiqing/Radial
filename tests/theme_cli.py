"""Theme integration with isolated preferences. Requires Pillow and PyMuPDF."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess
import time
import xml.etree.ElementTree as ET
import fitz
from PIL import Image
from pipe_client import send

THEMES = ("iris", "dusk", "lagoon", "peony", "paper", "aurora", "ember", "cobalt", "ink")


def verify(folder):
    exe = Path(os.getenv("TRACE_TEST_EXE", "release/Radial.exe")).resolve()
    ini = folder / "settings.ini"
    pipe = f"Trace.ThemeTest.{os.getpid()}"
    env = dict(os.environ, SCISKETCH_DATA_DIR=str(folder), TRACE_SETTINGS_FILE=str(ini),
               SCISKETCH_PIPE=pipe, TRACE_LOG="1")

    def request(op, **fields):
        return send(dict(op=op, **fields), pipe)

    def run(op, **fields):
        answer = request(op, **fields)
        assert answer["ok"], (op, answer)
        return answer

    def choose(name):
        result = run("settings", action="set", fields={"theme": name})
        assert result["values"]["theme"] == name and result["effectiveTheme"] == name

    def artwork():
        results = []
        for ext in ("svg", "png", "pdf"):
            path = folder / ("figure." + ext)
            run("export", path=str(path), transparent=True)
            if ext == "svg":
                results.append(ET.canonicalize(from_file=path))
            elif ext == "png":
                with Image.open(path) as image:
                    rgba = image.convert("RGBA")
                    assert rgba.getchannel("A").getextrema() == (0, 255)
                    results.append((rgba.size, rgba.tobytes()))
            else:
                with fitz.open(path) as pdf:
                    results.append(pdf[0].get_pixmap(alpha=True).samples)
        return results

    for phase in ("first", "restart", "fallback"):
        if phase == "fallback":
            ini.write_text("[General]\ntheme=retired-theme\n", encoding="utf8")
        proc = subprocess.Popen([str(exe)], env=env)
        try:
            for _ in range(150):
                try:
                    initial = run("settings")
                    break
                except OSError:
                    if proc.poll() is not None:
                        raise RuntimeError(proc.returncode)
                    time.sleep(.15)
            else:
                raise TimeoutError("theme test did not start")
            assert initial["values"]["theme"] == ("ink" if phase == "restart" else "system"),initial
            if phase == "restart":
                assert initial["values"]["cursorSize"] == 36 and initial["values"]["cursorContrast"]
                assert not initial["values"]["snapMarkers"]
            if phase != "first":
                continue
            before = run("settings")["revision"]
            after = run("settings",action="set",fields={"showGrid":True})["revision"]
            assert after == before + 1
            assert run("settings",action="set",fields={"showGrid":True})["revision"] == after
            assert request("settings",action="set",fields={"showGrid":False},expectedRevision=before)["code"] == "STATE_CONFLICT"
            assert run("settings")["values"]["showGrid"]
            run("settings",action="set",fields={"showGrid":False})
            assert initial["effectiveTheme"] in ("iris","dusk")
            assert not request("settings",action="set",fields={"cursorSize":30,"cursorContrast":True})["ok"]
            assert not run("settings")["values"]["cursorContrast"]
            run("settings",action="set",fields={"cursorSize":36,"cursorContrast":True,"snapMarkers":False})
            run("new")
            run("add",type="rect",id="sample",x=25,y=40,w=150,h=95,fill="#8fa8d0",stroke="#202020")
            run("save", path=str(folder/"saved.trace"))
            run("view",action="set",zoom=125,panX=47,panY=14)
            expected = artwork()
            for theme in THEMES:
                choose(theme)
                assert not run("info")["dirty"]
                assert run("selection")["ids"] == ["sample"]
                assert run("view")["zoom"] == 125
                assert expected == artwork(), theme
                run("ring",action="open",name="library",subject="常用")
                run("ring",action="close")
            assert not request("settings",action="set",fields={"theme":"invalid"})["ok"]
            assert not request("settings",action="set",fields={"effectiveTheme":"iris"})["ok"]
            assert run("settings")["effectiveTheme"]=="ink"
            run("tool",action="set",name="cubic")
            for x in (340,450,550):
                run("ui",action="click",x=x,y=380)
            choose("dusk")
            assert run("tool")["points"]==3
            run("tool",action="cancel")
            choose("ink")
            run("undo")
            assert run("info")["count"]==0
            time.sleep(1.2)
            assert ini.exists()
        finally:
            proc.terminate()
            proc.wait(timeout=8)
    print("PASS nine themes, state, SVG/PNG/PDF, preferences persistence and fallback")


if __name__ == "__main__":
    with TemporaryDirectory() as folder:
        verify(Path(folder))
