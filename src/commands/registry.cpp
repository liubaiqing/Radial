#include "commands/registry.h"
namespace trace::commands {
const QMap<QString,Spec> &registry()
{
    static const QMap<QString,Spec> specs{
        {"project",{Domain::Project,"action=list|example(name)|draft|fileInfo(path)|destination(folder,naming,format)|delete(path,confirm:true)","action",false,"always"}},
        {"artboard",{Domain::Project,"action=list|add|switch(index)|delete(index,confirm:true)","action",false,"always"}},
        {"save",{Domain::Project,"path to .radial or legacy .trace file, confirmMigration?:bool","persistence",false,"always"}},
        {"open",{Domain::Project,"path, replaces active project, check info.dirty first","project",false,"always"}},
        {"new",{Domain::Project,"replaces active project, check info.dirty and save first","project",false,"always"}},
        {"renameProject",{Domain::Project,"name: nonempty single line, up to 160 UTF-16 units, preserves path","project",false,"always"}},
        {"export",{Domain::Project,"path (.svg/.pdf/.png/.jpg), scope:content/selection/crop, rect:[x,y,w,h] for crop, dpi?, transparent?","persistence",false,"always"}},
        {"layers",{Domain::Layers,"action=list|select(ids)|rename(id,name)|flag(id or all:true,flag:hidden/locked/expanded,value:bool)|move(id,target,placement:before/after/into/root)|delete(ids)","action",true,"always"}},
        {"layer",{Domain::Layers,"mode:front/back/up/down, ids?","document",true,"always"}},
        {"group",{Domain::Layers,"group selected layers","document",true,"selection"}},
        {"ungroup",{Domain::Layers,"ungroup selection","document",true,"selection"}},
        {"part",{Domain::Selection,"id, edge or node (0-based), fields? {x,y} scene coordinates or {handle:1|2,x,y} or stroke fields, action=clear","action",true,"always"}},
        {"select",{Domain::Selection,"id, ids or clear:true","workspace",true,"always"}},
        {"selection",{Domain::Selection,"selected ids and properties","query",false,"always"}},
        {"selection.update",{Domain::Selection,"fields: object applied atomically to the selection or frame:{x,y,w,h,lockRatio} for multi-selection","document",false,"selection"}},
        {"clipCopy",{Domain::Clipboard,"copy selection to Trace clipboard","workspace",false,"selection"}},
        {"clipCut",{Domain::Clipboard,"cut selection to Trace clipboard","document",false,"selection"}},
        {"clipPaste",{Domain::Clipboard,"paste from Trace clipboard, dx?, dy?","document",false,"clipboard"}},
        {"copy",{Domain::Clipboard,"duplicate selection, dx?, dy?","document",true,"selection"}},
        {"flip",{Domain::Geometry,"axis:horizontal/vertical","document",true,"always"}},
        {"align",{Domain::Geometry,"axis:left/center/right/top/middle/bottom/spaceX/spaceY, reference:selection/last for alignment","document",true,"always"}},
        {"nudge",{Domain::Geometry,"dx, dy","document",true,"always"}},
        {"rotate",{Domain::Geometry,"degrees relative to current selection","document",true,"selection"}},
        {"path.join",{Domain::Geometry,"id,node,otherId,otherNode (zero-based); same id closes path","document",false,"always"}},
        {"path.open",{Domain::Geometry,"id,node (zero-based); split closed contour or break open path at interior node","document",false,"always"}},
        {"library",{Domain::Geometry,"action=list|save(name)|place(name,x,y)|delete(name,confirm:true)","action",false,"always"}},
        {"array",{Domain::Geometry,"mode=linear(dx,dy)|radial(degrees,cx,cy), count 1..256 including originals; 1 transforms in place","document",false,"selection"}},
        {"path.edit",{Domain::Geometry,"id, action=insert (optional at:[x,y])|curve|line with edge, remove with node, or reverse","document",false,"always"}},
        {"boolean",{Domain::Geometry,"mode=union|subtract|intersect|xor|divide on selected closed shapes","document",false,"selection"}},
        {"stroke",{Domain::Geometry,"select first, fields:{width(px),stroke,opacity(0..1),pattern,cap,start,end,startLength,startWidth,endLength,endWidth}","document",true,"selection"}},
        {"transform",{Domain::Geometry,"select first, matrix:[m11,m12,m21,m22,dx,dy]; for angles use op=rotate with degrees","document",true,"selection"}},
        {"cut",{Domain::Geometry,"x1,y1,x2,y2 for infinite cutting line, gap:0..1000 scene px (default 6), bordered:bool (default false), returns ids","document",true,"selection"}},
        {"add",{Domain::Items,"type, id?, x?, y?, w?, h?, points:[[x,y]], curve form + optional handles:[[dx,dy]], mathShapes by type + sides","document",true,"always"}},
        {"update",{Domain::Items,"id and item fields to change","document",true,"always"}},
        {"remove",{Domain::Items,"id or ids","document",true,"always"}},
        {"undo",{Domain::History,"undo on active board","document",false,"undo"}},
        {"redo",{Domain::History,"redo on active board","document",false,"redo"}},
        {"list",{Domain::Query,"items on active board","query",false,"always"}},
        {"help",{Domain::Query,"version, protocol, operations, usage, types, fields, categories. All indices zero-based.","query",false,"always"}},
        {"get",{Domain::Query,"id","query",false,"always"}},
        {"info",{Domain::Query,"active project, path, dirty flag, boards, undo and redo state","query",false,"always"}},
        {"catalog",{Domain::Query,"query? name? -> subjects, matches, preview","query",false,"always"}},
        {"batch",{Domain::Batch,"commands:[{op:...}], atomic drawing edits, results or index","document",false,"always"}},
        {"view",{Domain::Workspace,"action=get|fit|center|actual|set, zoom(1..1600),panX,panY,fineTune,panel:style/layers/closed","workspace",false,"always"}},
        {"settings",{Domain::Workspace,"read defaults and ranges, write fields:{...}","persistence",false,"always"}},
        {"shortcuts",{Domain::Workspace,"action=get|set(id,key e.g. Ctrl+J)|reset","persistence",false,"always"}},
        {"tool",{Domain::Workspace,"action=get|set(name,symbol?,sides?)|finish|cancel","workspace",false,"always"}},
        {"ring",{Domain::Workspace,"action=get|open(name:main/library/object,subject?)|wheel(delta)|pick(index)|curve(index)|close","workspace",false,"always"}},
        {"snapshot",{Domain::Window,"path: absolute .png, returns pixelRatio","persistence",false,"always"}},
        {"ui",{Domain::Window,"action=inspect|click|double|hover|drag(x,y,x2,y2,button?,shift?,ctrl?,alt?)|key(key)|text(text), window logical px","window",false,"always"}}
    };
    return specs;
}

QVariantMap describe()
{
    QVariantMap result;
    for (auto it=registry().cbegin();it!=registry().cend();++it) {
        const auto &s=it.value();
        result.insert(it.key(),QVariantMap{{"parameters",s.parameters},{"effect",s.effect},
            {"batch",s.batch},{"condition",s.condition},{"resource","command."+it.key()}});
    }
    return result;
}
}
