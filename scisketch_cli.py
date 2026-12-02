"""SciSketch CLI. With no arguments, reads a UTF-8 JSON command from stdin."""
import argparse
import json
import os
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", nargs="?", help="help, list, add, update, select, remove, zoom, open, save, export")
    parser.add_argument("--params", default="{}", help="JSON object containing command arguments")
    args = parser.parse_args()
    try:
        request = (dict(json.loads(args.params), op=args.operation)
                   if args.operation else json.load(sys.stdin))
        with open("\\\\.\\pipe\\" + os.environ.get("SCISKETCH_PIPE", "SciSketch.Editor"), "r+b", buffering=0) as pipe:
            pipe.write(json.dumps(request, ensure_ascii=True).encode() + b"\n")
            reply = json.loads(pipe.readline())
    except (OSError, ValueError, TypeError) as exc:
        reply = {"ok": False, "error": str(exc)}
    print(json.dumps(reply, ensure_ascii=True))
    return 0 if reply.get("ok") else 1


if __name__ == "__main__":
    sys.exit(main())
