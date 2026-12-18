{
    trace::Document d;
    trace::Item a,b;
    a.id="a"; a.points={{0,0},{40,0}};
    b.id="b"; b.points={{0,0},{10,10}}; b.pos={10,20};
    d.items={a,b};
    d.setSelection({"a","b"});
    const auto constrainedLine=[](const trace::Item &i) {
        return i.localToScene().map(QLineF(i.points.first(),i.points.last()));
    };
    check("平行与等长可以叠加",trace::setConstraint(d,"parallel").isEmpty() &&
          trace::setConstraint(d,"equalLength").isEmpty() &&
          QLineF(constrainedLine(d.items.last()).p2(),{50,20}).length()<1e-6);
    d.items.first().points.last()={0,80};
    trace::applyConstraints(d);
    check("源直线转动和拉长后持续联动",qAbs(constrainedLine(d.items.last()).dx())<1e-6 &&
          qAbs(constrainedLine(d.items.last()).length()-80)<1e-6);
    check("垂直替换平行且保留等长",trace::setConstraint(d,"perpendicular").isEmpty() &&
          qAbs(constrainedLine(d.items.last()).dy())<1e-6 &&
          qAbs(constrainedLine(d.items.last()).length()-80)<1e-6);
    const auto saved=trace::Item::fromJson(d.items.last().toJson());
    check("约束字段持久化",saved.constraintSource=="a" && saved.constraints==d.items.last().constraints);
    d.items.swapItemsAt(0,1);
    check("换层后拒绝反向循环约束",!trace::setConstraint(d,"parallel").isEmpty());
    d.items.first().locked=true;
    d.items.last().points.last()={0,33};
    trace::applyConstraints(d);
    check("锁定的从动对象不被改写",qAbs(constrainedLine(d.items.first()).length()-80)<1e-6);
    d.items.removeLast();
    trace::applyConstraints(d);
    check("删除源后清除关联",d.items.first().constraints.isEmpty());
    a=trace::Item::mathShape(trace::Item::mathShapes().first());
    a.id="c"; a.pos={80,15}; a.w=a.h=134;
    b=trace::Item::mathShape(trace::Item::mathShapes().first());
    b.id="d";
    d.items={a,b};
    d.setSelection({"c","d"});
    check("圆形约束拒绝直线模式",!trace::setConstraint(d,"parallel").isEmpty());
    check("同心与等半径",trace::setConstraint(d,"concentric").isEmpty() &&
          trace::setConstraint(d,"equalRadius").isEmpty() &&
          QLineF(d.items.last().geometryCenter(),a.geometryCenter()).length()<1e-6 &&
          qAbs(d.items.last().scenePath().boundingRect().width()-134)<1e-6);
    check("解除约束保留几何",trace::setConstraint(d,"clear").isEmpty() &&
          d.items.last().constraints.isEmpty() &&
          qAbs(d.items.last().scenePath().boundingRect().width()-134)<1e-6);
}
