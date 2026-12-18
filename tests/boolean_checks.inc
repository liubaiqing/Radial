    for (const QString mode:{"union","subtract","intersect","xor","divide"}) {
        trace::Document d;
        trace::Item r;
        r.kind=trace::Kind::Rect;
        r.w=r.h=100;
        const auto a=d.add(r).id;
        r.pos={50,0};
        const auto b=d.add(r).id;
        d.setSelection({a,b});
        const auto error=trace::booleanSelection(d,mode);
        const auto shape=d.find(a)->scenePath();
        const bool divide=mode=="divide";
        check("布尔运算 "+mode,error.isEmpty() && (divide ? d.selection.size()==3 :
             d.items.size()==1 && shape.contains({25,50})==(mode!="intersect") &&
             shape.contains({75,50})==(mode=="intersect" || mode=="union") &&
             shape.contains({125,50})==(mode=="xor" || mode=="union")));
    }
