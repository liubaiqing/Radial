"""Generate normalized textbook line drawings. Coordinates use an 80-unit drawing width."""
import json
import math
from pathlib import Path

masters = {}
def add(group, name, *parts):
    masters[name] = dict(group=group, parts=list(parts))
def line(*points):
    return [["M", *points[0]], *[["L", *p] for p in points[1:]]]
def poly(*points):
    return line(*points)+[["Z"]]
def oval(x,y,w,h):
    return [["E",x,y,w,h]]
def regular(n,r=34,cx=40,cy=35,angle=-90):
    return [(round(cx+r*math.cos(math.radians(angle+360*i/n)),3),
             round(cy+r*math.sin(math.radians(angle+360*i/n)),3)) for i in range(n)]
g="平面几何"
for n,name in [(3,"正三角形"),(4,"菱形"),(5,"正五边形"),(6,"正六边形"),(8,"正八边形")]:
    add(g,name,poly(*regular(n)))
for name,pts in {"直角三角形":[(0,60),(0,0),(80,60)],"等腰梯形":[(0,55),(16,5),(64,5),(80,55)],"平行四边形":[(0,55),(18,5),(80,5),(62,55)],"正方形":[(0,0),(56,0),(56,56),(0,56)]}.items():
    add(g,name,poly(*pts))
add(g,"圆",oval(0,0,60,60))
add(g,"圆环",oval(0,0,60,60),oval(12,12,36,36))
add(g,"月牙",[["M",0,0],["C",72,0,72,80,0,80],["C",20,53,20,27,0,0],["Z"]])
add(g,"扇形",[["M",0,60],["L",60,60],["C",60,27,33,0,0,0],["Z"]])
for n,symbol in [("加","＋"),("减","－"),("乘","×"),("除","÷")]:
    parts=[oval(0,0,60,60)]
    if n in ("加","减","除"):parts.append(line((12,30),(48,30)))
    if n=="加":parts.append(line((30,12),(30,48)))
    if n=="乘":parts.extend([line((17,17),(43,43)),line((43,17),(17,43))])
    if n=="除":parts.extend([oval(28,17,4,4),oval(28,39,4,4)])
    add(g,"圈"+n,*parts)
f="流程与标注"
add(f,"开始与结束",[["R",0,0,80,34,17]])
add(f,"流程处理",[["R",0,0,80,42,2]])
add(f,"流程判断",poly((0,25),(40,0),(80,25),(40,50)))
add(f,"预定义过程",poly((0,0),(80,0),(80,45),(0,45)),line((9,0),(9,45)),line((71,0),(71,45)))
add(f,"文档",[["M",0,0],["L",80,0],["L",80,42],["C",55,21,25,62,0,42],["Z"]])
add(f,"对话框",poly((0,0),(80,0),(80,38),(32,38),(19,50),(20,38),(0,38)))
add(f,"手动输入",poly((0,14),(80,0),(80,47),(0,47)))
add(f,"延迟",[["M",0,0],["L",52,0],["C",86,0,86,48,52,48],["L",0,48],["Z"]])
a="连接与箭头"
add(a,"直角连接线",line((0,52),(28,52),(28,8),(80,8)))
add(a,"圆角连接线",[["M",0,52],["L",21,52],["Q",29,52,29,44],["L",29,16],["Q",29,8,37,8],["L",80,8]])
add(a,"曲线连接线",[["M",0,50],["C",42,50,38,4,80,4]])
add(a,"块箭头",poly((0,16),(48,16),(48,0),(80,28),(48,56),(48,40),(0,40)))
add(a,"双向块箭头",poly((0,28),(22,4),(22,17),(58,17),(58,4),(80,28),(58,52),(58,39),(22,39),(22,52)))
add(a,"转向块箭头",poly((0,55),(0,19),(46,19),(46,5),(73,28),(46,51),(46,37),(17,37),(17,55)))
add(a,"四向块箭头",poly((40,0),(53,15),(46,15),(46,28),(59,28),(59,21),(75,35),(59,49),(59,42),(46,42),(46,55),(53,55),(40,70),(27,55),(34,55),(34,42),(21,42),(21,49),(5,35),(21,21),(21,28),(34,28),(34,15),(27,15)))
d="立体几何"
add(d,"球体",oval(0,0,70,70),oval(0,26,70,18),oval(22,0,26,70))
for top,bottom,name in [(0,32,"圆锥"),(16,32,"圆台"),(32,32,"空心圆柱")]:
    pieces=[oval(40-bottom,53,2*bottom,14),line((40-top,6),(40-bottom,60)),line((40+top,6),(40+bottom,60))]
    if top:pieces.append(oval(40-top,0,2*top,12))
    if name=="空心圆柱":pieces.append(oval(22,3,36,6))
    add(d,name,*pieces)
for n in (3,4,6):
    base=[(x,54+y*.38) for x,y in regular(n,33,40,0,10)]
    for mode,word in [(0,"棱锥"),(.58,"棱台"),(1,"棱柱")]:
        top=[(40+(x-40)*mode,10+(y-54)*mode) for x,y in base]
        pieces=[poly(*base),*[line(b,t) for b,t in zip(base,top)]]
        if mode:pieces.append(poly(*top))
        add(d,"三四五六"[n-3]+word,*pieces)
add(d,"双曲面",[["M",5,5],["Q",35,32,5,60]], [["M",75,5],["Q",45,32,75,60]],oval(5,0,70,10),oval(5,55,70,10))
m="工程力学"
for name,pts in {"工字截面":[(0,0),(60,0),(60,7),(34,7),(34,53),(60,53),(60,60),(0,60),(0,53),(26,53),(26,7),(0,7)],"槽形截面":[(0,0),(8,0),(8,48),(52,48),(52,0),(60,0),(60,56),(0,56)],"角钢截面":[(0,0),(8,0),(8,50),(60,50),(60,58),(0,58)]}.items():add(m,name,poly(*pts))
for rollers in [False,True]:
    pieces=[poly((32,0),(8,40),(56,40)),oval(29,3,6,6)]
    if rollers:pieces.extend([oval(13,41,10,10),oval(41,41,10,10)])
    h=53 if rollers else 44
    pieces.extend([line((4,h),(60,h)),*[line((x,h),(x-5,h+6)) for x in range(10,61,9)]])
    add(m,"滚动支座" if rollers else "铰支座",*pieces)
for slope in (False,True):
    pieces=[line((0,26 if slope else 0),(80,0))]
    for x in range(0,81,20):
        y=26*(1-x/80) if slope else 0
        pieces.extend([line((x,y),(x,48)),[["F"],*poly((x,48),(x-3,39),(x+3,39))]])
    add(m,"线性分布载荷" if slope else "均布载荷",*pieces)
add(m,"螺旋弹簧",line(*[(40+(.35*i)*math.cos(i*.22),35+(.35*i)*math.sin(i*.22)) for i in range(90)]))
s="信号与电路"
add(s,"方波",line(*[(0,40),(12,40),(12,5),(32,5),(32,40),(52,40),(52,5),(72,5),(72,40),(82,40)]))
add(s,"正弦波",line(*[(i,25-20*math.sin(i*math.pi/40)) for i in range(81)]))
add(s,"常开开关",line((0,25),(20,25)),oval(20,22,6,6),line((25,22),(54,5)),oval(54,22,6,6),line((60,25),(80,25)))
add(s,"非门",poly((15,0),(15,44),(55,22)),oval(55,18,8,8),line((0,22),(15,22)),line((63,22),(80,22)))
add(s,"与门",[["M",18,0],["L",40,0],["C",70,0,70,44,40,44],["L",18,44],["Z"]],line((0,11),(18,11)),line((0,33),(18,33)),line((62,22),(80,22)))
add(s,"运算放大器",poly((16,0),(16,54),(66,27)),line((0,14),(16,14)),line((0,40),(16,40)),line((66,27),(80,27)),line((21,14),(29,14)),line((25,10),(25,18)),line((21,40),(29,40)))
root=Path(__file__).resolve().parents[1]
(root/"components/textbook_data.h").write_text('#pragma once\nstatic constexpr char textbookData[]=R"JSON('+json.dumps(masters,ensure_ascii=False,separators=(",",":"))+')JSON";\n',encoding='utf8')
