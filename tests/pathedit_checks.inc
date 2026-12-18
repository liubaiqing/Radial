{
    trace::Document d;
    trace::Item path;
    path.id="pathTest";
    path.points={{0,0},{100,0}};
    path.ensureEdges();
    d.items.append(path);
    auto edit=[&](QString action,int index=0){
        return trace::editPath(d,{{"action",action},{"id",path.id},{"edge",index},{"node",index}});
    };
    check("路径插点与删除",edit("insert").isEmpty() && d.items.first().nodes.size()==3 &&
          edit("remove",1).isEmpty() && d.items.first().nodes.size()==2);
    check("直线转三次曲线",edit("curve").isEmpty() && d.items.first().edges.first().curved);
    const auto original=d.items.first().localPath();
    check("曲线插点保持原形",edit("insert").isEmpty() &&
          QLineF(original.pointAtPercent(.25),d.items.first().edgePath(d.items.first().edges.first()).pointAtPercent(.5)).length()<1e-6);
    const auto saved=d.items.first().toJson();
    check("拒绝删除相邻曲线的节点",!edit("remove",1).isEmpty() && d.items.first().toJson()==saved);
    check("路径反向和曲线转直线",edit("reverse").isEmpty() && d.items.first().nodes.first()==QPointF(100,0) &&
          edit("line").isEmpty() && !d.items.first().edges.first().curved);
}
