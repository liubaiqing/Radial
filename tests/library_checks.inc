{
    trace::Document source,target;
    trace::Item sample;
    sample.points={{0,0},{12,0}};
    sample.stroke=Qt::red;
    const auto one=source.add(sample).id;
    sample.pos={6,18};
    const auto two=source.add(sample).id;
    source.setSelection({one,two});
    source.groupSelected();
    const auto name=QStringLiteral("双线元件");
    const auto original=source.state();
    const QVariantMap save{{"op","library"},{"action","save"},{"name",name}};
    check("保存本机组合元件不改变原工程",trace::libraryCommand(source,save).value("ok").toBool() &&
          source.state()==original && trace::libraryCommand(target,{{"action","list"}}).value("names").toStringList().contains(name));
    check("元件库拒绝同名和非法名称",!trace::libraryCommand(source,save).value("ok").toBool() &&
          !trace::libraryCommand(source,{{"action","save"},{"name","../bad"}}).value("ok").toBool());
    const auto empty=target.state();
    check("非法放置坐标不产生图层",!trace::libraryCommand(target,{{"action","place"},{"name",name},{"x","abc"},{"y",1}}).value("ok").toBool() &&
          target.state()==empty);
    const QVariantMap place{{"action","place"},{"name",name},{"x",51},{"y",32}};
    const auto first=trace::libraryCommand(target,place);
    check("元件跨工程按中心放置并保留组",first.value("ok").toBool() && target.items.size()==2 &&
          !target.items.first().group.isEmpty() && target.items.first().group==target.items.last().group &&
          QLineF(target.selectionBounds().center(),QPointF(51,32)).length()<1e-5);
    if(!target.items.isEmpty()) target.items.first().stroke=Qt::green;
    const auto next=trace::libraryCommand(target,place);
    check("重复取用生成独立组和图形",next.value("ok").toBool() && target.items.size()==4 &&
          target.items.first().group!=target.items.last().group && target.items.last().stroke==Qt::red &&
          target.items.first().stroke==Qt::green);
    const auto beforeDelete=target.state();
    check("删除库条目保留已放置图形",trace::libraryCommand(target,{{"action","delete"},{"name",name}}).value("ok").toBool() &&
          !trace::libraryCommand(target,place).value("ok").toBool() && beforeDelete==target.state());
}
