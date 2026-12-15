"""Additional public protocol invariants. Invoked in the isolated live_cli desktop."""
def verify(need, command, base, pipe):
    help_data=need("help")
    specs=help_data["commands"]
    assert set(specs)==set(help_data["usage"]) and specs["copy"]["batch"]
    assert not specs["save"]["batch"] and specs["selection.update"]["condition"]=="selection"
    settings=need("settings")
    assert set(settings["defaults"])==set(settings["values"])
    invalid=command("settings",action="set",fields={"hold":120,"gap":901})
    assert not invalid["ok"] and need("settings")["values"]==settings["values"]
    initial=need("project.new")
    need("batch",commands=[dict(op="nudge",dx=1,dy=1),dict(op="align",axis="left"),dict(op="flip")])
    assert need("info")["count"]==0
    a=need("info")
    assert a["projectId"]==initial["projectId"]
    need("add",type="rect",id="probe",x=0,y=0,w=20,h=10)
    need("clipboard.copy")
    assert need("info")["count"]==1
    need("selection.duplicate")
    assert need("info")["count"]==2
    rev=need("undo")["revision"]
    assert need("info")["canRedo"]
    bad=command("batch",commands=[dict(op="add",type="rect"),dict(op="new")])
    assert not bad["ok"] and bad["index"]==1 and bad["revision"]==rev,bad
    assert need("info")["canRedo"]
    assert need("redo")["revision"]>rev
    assert command("undo",expectedRevision=rev)["code"]=="STATE_CONFLICT"
    before=need("info")
    done=need("batch",commands=[dict(op="add",type="rect"),dict(op="add",type="rect")])
    assert done["revision"]==before["revision"]+1
    need("undo")
    assert need("info")["count"]==2
    assert not command("layer",mode="unlisted")["ok"]
    assert not command("settings",action="get",fields={"hold":122})["ok"]
    need("new")
    old=need("info")
    assert command("add",type="rect",expectedProjectId=a["projectId"])["code"]=="STATE_CONFLICT"
    def anchors(tool):
        need("tool",action="set",name=tool)
        for x,y in [(350,340),(430,410),(510,360)]:
            need("ui",action="click",x=x,y=y)
        state=need("tool")
        assert state["points"]==3 and state["previewActive"],state
    anchors("cubic")
    other=need("board.create")
    assert other["boardId"]!=old["boardId"]
    assert command("add",type="rect",expectedBoardId=old["boardId"])["code"]=="STATE_CONFLICT"
    assert command("save",path=str(base/"pending.trace"))["code"]=="USER_BUSY"
    assert not (base/"pending.trace").exists()
    assert command("artboard",action="delete",index=0,confirm=True)["code"]=="USER_BUSY"
    anchors("pen")
    for i,name in enumerate(["cubic","pen"]):
        need("board.activate",index=i)
        state=need("tool")
        assert state["name"]==name and state["points"]==3,state
        need("tool",action="finish")
        assert need("info")["count"]==1
    need("save",path=str(base/"finished.trace"))
    need("new")
    import json, time
    with open(chr(92)*2+"."+chr(92)+"pipe"+chr(92)+pipe,"r+b",buffering=0) as client:
        requests=[dict(op="add",type="rect",id=f"temp{i}") for i in range(1800)]
        client.write(json.dumps(dict(op="batch",commands=requests)).encode()+b"\n")
        time.sleep(.015)
        assert need("info")["count"]==0
        need("add",type="rect",id="winner")
        conflict=json.loads(client.readline())
        assert conflict.get("code")=="STATE_CONFLICT",str(conflict)[:150]
        assert need("info")["count"]==1 and need("get",id="winner")["ok"]
    need("new")
    print("architecture: shared commands, conflict, redo, batch and board sessions PASS")
