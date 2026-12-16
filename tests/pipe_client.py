"""最小命名管道客户端：向运行中的Radial 窗口发送一条 JSON 命令。"""
import json
import os
import sys


def send(command, pipe_name=None, timeout=30):
    name = pipe_name or os.environ.get("SCISKETCH_PIPE", "Trace.Editor")
    endpoint = "\\\\.\\pipe\\" + name
    payload = json.dumps(command).encode() + b"\n"
    with open(endpoint, "r+b", buffering=0) as pipe:
        pipe.write(payload)
        reply = pipe.readline()
    return json.loads(reply.decode("utf8"))


if __name__ == "__main__":
    raw = sys.stdin.buffer.read().strip()
    print(json.dumps(send(json.loads(raw)), ensure_ascii=False))
