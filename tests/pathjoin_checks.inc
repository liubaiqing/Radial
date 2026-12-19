{
    trace::Document paths;
    trace::Item a;
    a.points={{0,0},{50,0}};
    const auto left=paths.add(a).id;
    trace::Item b;
    b.pos={50,0};
    b.points={{0,60},{0,0}};
    b.stroke=Qt::red;
    b.width=8;
    b.lineStyle={{"start","triangle"},{"startWidth",12}};
    b.ensureEdges();
    b.edges[0].curved=true;
    b.edges[0].c1={12,50};
    b.edges[0].c2={10,25};
    const auto right=paths.add(b).id;
    paths.find(right)->locked=true;
    check("连接跳过锁定路径",trace::pathAction(paths,left,1).isEmpty() &&
          !trace::joinPaths(paths,left,1,right,1).isEmpty() && paths.items.size()==2);
    paths.find(right)->locked=false;
    check("端点对齐只提示连接",trace::pathAction(paths,left,1).value("otherId")==right && paths.items.size()==2);
    {
        auto ambiguous=paths;
        auto third=a;
        third.pos={50,0};
        ambiguous.add(third);
        check("三端汇聚不按层序猜测目标",trace::pathAction(ambiguous,left,1).isEmpty());
        auto marked=paths;
        marked.find(left)->lineStyle["end"]="triangle";
        const auto saved=marked.state();
        check("连接处箭头受保护",trace::pathAction(marked,left,1).isEmpty() &&
              !trace::joinPaths(marked,left,1,right,1).isEmpty() && marked.state()==saved);
    }
    const bool joined=trace::joinPaths(paths,left,1,right,1).isEmpty();
    const auto combined=paths.items.first();
    check("反向连接共用节点并保留颜色线宽、控制柄和箭头",joined && paths.items.size()==1 &&
          paths.selection.contains(left) && combined.edges.size()==2 && combined.nodes.size()==3 &&
          combined.edges.last().from==1 && combined.edges.last().c1==QPointF(60,25) &&
          combined.edges.last().c2==QPointF(62,50) && combined.edges.last().style.value("end")=="triangle" &&
          combined.edges.last().style.value("endWidth").toInt()==12 &&
          combined.edges.last().style.value("width").toInt()==8 &&
          QColor(combined.edges.last().style.value("stroke").toString())==Qt::red);
    const bool loop=trace::joinPaths(paths,left,0,left,2).isEmpty();
    check("首尾补边闭合",loop && paths.items.first().edges.size()==3 && paths.items.first().edges.last().to==0);
    const bool opened=trace::openPath(paths,left,1).isEmpty();
    check("节点断开后重合再连接无多余边",opened && paths.items.first().nodes.size()==4 &&
          trace::joinPaths(paths,left,0,left,3).isEmpty() &&
          paths.items.first().nodes.size()==3 && paths.items.first().edges.size()==3);
}
