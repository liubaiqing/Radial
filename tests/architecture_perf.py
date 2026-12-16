"""Run from the repository root. Uses an isolated editor and synthetic documents."""
import hashlib, json, os, tempfile, time, subprocess, statistics, math, datetime, sys
from pathlib import Path
import psutil
from pipe_client import send

def measure(n):
    pipe = f"Trace.Perf.{os.getpid()}.{n}"
    exe = Path(os.environ.get("TRACE_TEST_EXE","build/ninja/Radial.exe")).resolve()
    log = exe.with_name("trace.log")
    offset = log.stat().st_size if log.exists() else 0
    with tempfile.TemporaryDirectory() as temp:
        proc = subprocess.Popen([str(exe)], env=dict(os.environ, SCISKETCH_PIPE=pipe,
            SCISKETCH_DATA_DIR=temp, TRACE_LOG="1", **({} if "--no-frames" in sys.argv else {"TRACE_FRAME_TIMES":"1"})))
        samples = {}
        def run(op, metric=None, **args):
            t = time.perf_counter()
            result = send(dict(op=op, **args), pipe)
            assert result["ok"],result
            if metric:
                samples.setdefault(metric,[]).append(round(1000*(time.perf_counter()-t),3))
            return result
        try:
            for _ in range(150):
                try:
                    run("info")
                    break
                except OSError:
                    if proc.poll() is not None: raise RuntimeError(f"editor exited {proc.returncode}")
                    time.sleep(.1)
            path = Path(temp)/"sample.trace"
            path.write_text(json.dumps(dict(version=3,boards=[dict(items=[
                dict(type="rect",id=f"r{i}",x=(i%100)*12,y=i//100*12,w=9,h=9)
                for i in range(n)])])))
            run("open",path=str(path))
            assert run("info")["count"]==n
            run("view",action="set",zoom=100,panX=0,panY=0)
            settled="--settled" in sys.argv
            for i in range(20 if settled or "--extended" in sys.argv else 5):
                run("batch","batch",commands=[dict(op="add",type="rect",x=k*4,y=i*3,w=10,h=8)
                     for k in range(12)]+[dict(op="update",id="r0",x=20+i)])
                run("undo","undo")
                run("select",ids=["r0","r1","r2"])
                v=run("view")
                x,y=map(int,v["origin"])
                # Separate dispatch time from the preceding undo/selection render.
                if settled: time.sleep(.080)
                run("ui","drag",action="drag",x=x+5,y=y+5,x2=x+32,y2=y+22)
                run("tool",action="set",name="cubic")
                for k in range(4):
                    run("ui","input",action="click",x=330+k*40,y=350+k%2*40)
                    time.sleep(.02)
                if settled: time.sleep(.080)
                run("tool","curve",action="finish")
            time.sleep(.25)
            peak=psutil.Process(proc.pid).memory_info().peak_wset
        finally:
            proc.terminate()
            proc.wait()
        frames=[int(line.split()[-1])/1000 for line in log.read_bytes()[offset:].splitlines() if b"frame_us " in line]
        if frames: samples["frame"]=frames
        return dict(count=n,peakBytes=peak,ms={k:[round(statistics.median(v),3),
            sorted(v)[math.ceil(.95*len(v))-1]] for k,v in samples.items()},raw=samples)

if __name__=="__main__":
    for size in ((1000,) if "--medium" in sys.argv else (100,1000,10000)):
        record=measure(size)
        binary=Path(os.environ.get("TRACE_TEST_EXE","build/ninja/Radial.exe")).resolve()
        record.update(binary=binary.name,sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),
            settled="--settled" in sys.argv,framesEnabled="--no-frames" not in sys.argv,time=datetime.datetime.now().astimezone().isoformat(),
            revision=subprocess.check_output(["git","rev-parse","HEAD"],text=True).strip())
        print(size,record["ms"],flush=True)
        with Path(sys.argv[1]).open("a",encoding="utf8") as result:
            result.write(json.dumps(record)+chr(10))
