"""三环手势与编辑行为的自检：启动应用 --selftest，读取逐项结果。

用法：python tests/ui_test.py
"""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    exe = Path(os.environ["TRACE_TEST_EXE"]).resolve() if os.environ.get("TRACE_TEST_EXE") else ROOT / "build/ninja/Radial.exe"
    if not exe.exists():
        exe = ROOT / "release/Radial.exe"
    env = dict(os.environ)
    env.pop("TRACE_LOG", None)
    qt_bin = ROOT / "build/qt-sdk/6.8.3/mingw_64/bin"
    if qt_bin.exists():
        env["PATH"] = str(qt_bin) + os.pathsep + env.get("PATH", "")
    with tempfile.TemporaryDirectory() as temp:
        out = Path(temp) / "selftest.json"
        env["SCISKETCH_DATA_DIR"] = temp
        proc = subprocess.run([str(exe), "--selftest", str(out)], env=env, timeout=120)
        if not out.exists():
            raise SystemExit(f"自检未产出结果（exit={proc.returncode}）")
        rows = json.loads(out.read_text(encoding="utf8"))
    failures = [row for row in rows if not row["ok"]]
    for row in rows:
        print(f"{'PASS' if row['ok'] else 'FAIL'}  {row['name']}  {row['detail']}")
    print(f"共 {len(rows)} 项，失败 {len(failures)} 项")
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
