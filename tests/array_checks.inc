{
    trace::Document arrayDoc;
    trace::Item seed;
    seed.points={{0,0},{10,0}};
    seed.pos={12,3};
    const auto original=arrayDoc.add(seed).id;
    arrayDoc.setSelection({original});
    const auto before=arrayDoc.state();
    {
        auto probe=arrayDoc;
        auto &line=probe.items.first();
        line.lineStyle["pattern"]="dash";
        check("虚线尾端空隙不计为副本重叠",!trace::arrayOverlaps(probe,{QTransform::fromTranslate(9,0)}));
        line.lineStyle["pattern"]="solid";
        check("实线末端仍检测相交",trace::arrayOverlaps(probe,{QTransform::fromTranslate(9,0)}));
        line.lineStyle["opacity"]=0;
        check("全透明描边不占用排列范围",!trace::arrayOverlaps(probe,{QTransform::fromTranslate(1,0)}));
        line.kind=trace::Kind::Text;
        line.text="Test";
        line.stroke=Qt::black;
        check("文字轮廓可检测重叠",trace::arrayOverlaps(probe,{QTransform::fromTranslate(.1,0)}));
    }
    check("直线副本重合与平行错开", trace::arrayOverlaps(arrayDoc,{QTransform::fromTranslate(4,0)}) &&
          !trace::arrayOverlaps(arrayDoc,{QTransform::fromTranslate(4,12)}));
    check("无效阵列不改变工程和选区",!trace::arraySelection(arrayDoc,{{"mode","linear"},{"count",2.5},{"dx",1}}).isEmpty() &&
          !trace::arraySelection(arrayDoc,{{"mode","radial"},{"count",12},{"degrees",360}}).isEmpty() &&
          arrayDoc.state()==before);
    QVector<QTransform> ghosts;
    const auto error=trace::arrayTransforms(arrayDoc,{{"mode","radial"},{"count",4},{"cx",2},{"cy",3},{"degrees",90}},ghosts);
    check("阵列预览只读且含全部副本变换",error.isEmpty() && ghosts.size()==3 &&
          QLineF(ghosts.first().map(seed.pos),QPointF(2,-7)).length()<1e-7 && arrayDoc.state()==before);
    const auto spin=trace::arraySelection(arrayDoc,{{"mode","radial"},{"count",4},{"cx",2},{"cy",3},{"degrees",90}});
    check("环形阵列保留原件并按指定中心逆时针旋转",spin.isEmpty() && arrayDoc.items.size()==4 &&
          arrayDoc.selection.size()==3 && arrayDoc.items[0].pos==QPointF(12,3) &&
          QLineF(arrayDoc.items[1].pos,QPointF(2,-7)).length()<1e-7 &&
          QLineF(arrayDoc.items[3].pos,QPointF(2,13)).length()<1e-7);
    arrayDoc.setSelection({original});
    const auto move=trace::arraySelection(arrayDoc,{{"mode","linear"},{"count",1},{"dx",-2},{"dy",7}});
    const auto series=trace::arraySelection(arrayDoc,{{"mode","linear"},{"count",3},{"dx",5.5}});
    check("精确移动后线性阵列",move.isEmpty() && series.isEmpty() && arrayDoc.items.size()==6 &&
          arrayDoc.items.last().pos==QPointF(21,10) && arrayDoc.find(original)->pos==QPointF(10,10));
}
