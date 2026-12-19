{
    trace::Item corner;
    corner.points={{40,105},{40,40},{112,40}};
    corner.width=20;
    corner.stroke=Qt::blue;
    corner.ensureEdges();
    corner.edges.last().style={{"stroke","#ff0000"},{"width",10}};
    auto drawJoin=[](const trace::Item &item) {
        QImage pixels(150,150,QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
        QPainter paint(&pixels);
        trace::ArtworkRenderer::paintItem(&paint,item);
        paint.end();
        return pixels;
    };
    const auto mixed=drawJoin(corner);
    check("异宽转角沿轮廓交点分色",mixed.pixelColor(31,38)==Qt::blue &&
          mixed.pixelColor(37,36)==Qt::red && mixed.pixelColor(29,38).alpha()==0);
    {
        auto arrow=corner;
        arrow.edges.last().style["end"]="triangle";
        const auto result=drawJoin(arrow);
        check("外端箭头保留内侧异宽分界",result.pixelColor(31,38)==Qt::blue &&
              result.pixelColor(37,36)==Qt::red && !result.pixelColor(113,40).alpha());
        auto part=corner;
        part.kind=trace::Kind::Symbol;
        for (auto &edge:part.edges) edge.style["part"]=0;
        check("元件内部连续轮廓接缝",drawJoin(part).pixelColor(31,38)==Qt::blue);
        part.edges.last().style["part"]=1;
        check("不同元件部件不桥接",!drawJoin(part).pixelColor(31,38).alpha());
        auto dash=corner;
        dash.nodes={{10,50},{20,50},{90,50}};
        dash.width=2;
        dash.lineStyle["pattern"]="dash";
        dash.edges.last().style.remove("width");
        const auto split=drawJoin(dash);
        dash.edges.last().style={};
        const auto whole=drawJoin(dash);
        bool same=true;
        for (int x=11;x<89;++x)
            same &= split.pixelColor(x,50).alpha()==whole.pixelColor(x,50).alpha();
        check("虚线仅改色不重启节距",same && !split.pixelColor(21,50).alpha());
        dash.nodes={{10,50},{20,50},{20,90}};
        const auto oldCorner=drawJoin(dash);
        dash.lineStyle["fitDashCorners"]=true;
        const auto fitted=drawJoin(dash);
        check("新虚线转角保留着墨，旧线保持节距",!oldCorner.pixelColor(19,50).alpha() &&
              fitted.pixelColor(19,50).alpha() && fitted.pixelColor(20,49).alpha() &&
              !fitted.pixelColor(15,50).alpha());
        dash.lineStyle["absoluteDash"]=QJsonArray{8,5};
        check("指定节距不参与转角调整",!drawJoin(dash).pixelColor(19,50).alpha());
    }
    corner.lineStyle["opacity"]=0.5;
    const auto translucent=drawJoin(corner);
    check("异色转角内侧不重复叠色",qAbs(translucent.pixelColor(44,43).alpha()-128)<=1);
    for (auto bg:{QColor(Qt::transparent),QColor(Qt::white),QColor("#101020")}) {
        QImage tile(150,150,QImage::Format_ARGB32_Premultiplied);
        tile.fill(bg);
        QPainter brush(&tile);
        brush.setRenderHint(QPainter::Antialiasing);
        trace::ArtworkRenderer::paintItem(&brush,corner);
        brush.end();
        bool even=true;
        for(int x=33;x<48;++x) {
            const auto px=tile.pixelColor(x,40+(x-40)/2);
            even &= bg.alpha() ? qAbs(px.green()-bg.green()/2)<=2 : qAbs(px.alpha()-128)<=1;
        }
        check("半透明分界单次覆盖 "+bg.name(QColor::HexArgb),even);
    }
    corner.pos={10,13};
    check("异宽墨迹边界跟随图层平移",
          trace::ArtworkRenderer::mixedStrokeBounds(corner)==QRectF(40,48,82,70));
    corner.pos={};
    corner.edges.first().curved=true;
    corner.edges.first().c1={34,90};
    corner.edges.first().c2={40,68};
    corner.edges.last().style["opacity"]=0.8;
    const auto curved=drawJoin(corner);
    check("曲线和直线按端点切线衔接",qAbs(curved.pixelColor(31,38).alpha()-128)<=1 &&
          qAbs(curved.pixelColor(37,36).alpha()-204)<=1);
    corner.edges.first().curved=false;
    corner.nodes.last()={42,105};
    check("锐角限制外伸长度",trace::ArtworkRenderer::mixedStrokeBounds(corner).top()>25);
}
{
    trace::Item peak;
    peak.id="mixed-peak";
    peak.points={{0,200},{100,0},{200,200}};
    peak.width=20;
    peak.stroke=Qt::blue;
    peak.ensureEdges();
    peak.edges.last().style={{"stroke","#ff0000"},{"width",30}};
    trace::Document doc;
    doc.items={peak};
    doc.setSelection({peak.id});
    // Outer offsets meet at y=-12.5*sqrt(5). Even content's 8 px
    // padding would lose the tip without the mixed-ink bounds.
    for (const QString scope:{"selection","content","crop"}) {
        auto write=[&](QString suffix) {
            const auto path=scratch.filePath("mixed-peak-"+scope+"."+suffix);
            return trace::writeArtwork(doc,"",path,scope,96,true,{80,-10,52,48}) ? path : QString();
        };
        QImage png(write("png"));
        bool clearTop=true,red=false,blue=false;
        if (png.height()>10) {
            for (int x=0;x<png.width();++x) {
                clearTop &= !png.pixelColor(x,0).alpha();
                for (int y=1;y<=9;++y) {
                    const auto ink=png.pixelColor(x,y);
                    red |= ink.alpha()>128 && ink.red()>ink.blue();
                    blue |= ink.alpha()>128 && ink.blue()>ink.red();
                }
            }
        }
        check("混色尖角 PNG 导出 "+scope,red && blue && (scope=="crop"
              ? png.size()==QSize(52,48) && !clearTop : clearTop && png.height()>=244));
        QFile svg(write("svg"));
        const auto xml=svg.open(QIODevice::ReadOnly) ? svg.readAll() : QByteArray();
        const auto box=QRegularExpression(R"(viewBox="0 0 (\d+) (\d+))").match(QString::fromUtf8(xml));
        check("混色尖角 SVG 矢量画幅 "+scope,box.hasMatch() && (xml.contains("<path") || xml.contains("<polygon")) &&
              (scope=="crop" ? box.captured(1)=="52" && box.captured(2)=="48" : box.captured(2).toInt()>=244));
        QFile pdf(write("pdf"));
        const auto data=pdf.open(QIODevice::ReadOnly) ? pdf.readAll() : QByteArray();
        const auto page=QRegularExpression(R"(/MediaBox\s*\[\s*0[.0]*\s+0[.0]*\s+([\d.]+)\s+([\d.]+))")
                            .match(QString::fromLatin1(data));
        check("混色尖角 PDF 页面尺寸 "+scope,data.startsWith("%PDF-") && page.hasMatch() &&
              (scope=="crop" ? qAbs(page.captured(1).toDouble()-39)<=1 && qAbs(page.captured(2).toDouble()-36)<=1
                             : page.captured(2).toDouble()>=182));
    }
}
