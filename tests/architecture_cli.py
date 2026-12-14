"""Additional public protocol invariants. Invoked in the isolated live_cli desktop."""
def verify(need, command, base):
    initial=need("project.new")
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
    print("architecture: shared commands, conflict, redo, batch and board sessions PASS")
