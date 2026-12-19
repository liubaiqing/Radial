#include "rendering/artwork.h"
#include <QCache>
#include "core/document.h"

#include <QJsonDocument>
#include <QPainterPathStroker>
#include <QHash>
#include <QSvgRenderer>

#include "geometry/session_symbols.h"
#include "services/formula.h"
#include <QTransform>
#include <algorithm>
#include <optional>

namespace trace {

void ArtworkRenderer::paint(const Document &document,QPainter *painter, const QRectF &visible, const QVector<QRectF> &bounds,
                     const Document::CutPieces &preview)
{
    const auto &items=document.items;
    painter->setRenderHint(QPainter::Antialiasing,true);
    const bool cull=bounds.size()==items.size();
    for (qsizetype i=0;i<items.size();++i) {
        if (!preview.isEmpty()) {
            const auto it=preview.constFind(items.at(i).id);
            if (it!=preview.cend()) {
                paintItem(painter,it->first);
                paintItem(painter,it->second);
                continue;
            }
        }
        if (cull && !visible.intersects(bounds.at(i))) continue;
        if (!document.isVisible(items.at(i))) continue;
        paintItem(painter,items.at(i));
    }
}

namespace {

QSvgRenderer *sessionRenderer(const Item &item)
{
    const QString name = item.symbol;
    static QCache<QString,QSvgRenderer> cache(128);
    const QString key = name + item.stroke.name(QColor::HexArgb) + item.fill.name(QColor::HexArgb) + QString::number(item.width);
    if (auto *cached = cache.object(key)) return cached;

    const QJsonObject entry = sessionSymbols().value(name).toObject();
    const double w = entry.value(QStringLiteral("w")).toDouble(60);
    const double h = entry.value(QStringLiteral("h")).toDouble(55);
    QString svg = QStringLiteral(
                      "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %1 %2\" "
                      "fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\">")
                      .arg(w)
                      .arg(h);
    for (const QJsonValue &value : entry.value(QStringLiteral("parts")).toArray()) {
        const QJsonObject part = value.toObject();
        svg += QStringLiteral("<path d=\"%1\"").arg(part.value(QStringLiteral("d")).toString());
        QString fill = part.value(QStringLiteral("fill")).toString();
        if (item.isFilled() && !fill.isEmpty() && fill != "none") {
            fill = item.fill.name();
            svg += QStringLiteral(" fill-opacity='%1'").arg(item.fill.alphaF());
        }
        svg += fill.isEmpty() ? QStringLiteral(" fill=\"none\"")
                              : QStringLiteral(" fill=\"%1\"").arg(fill);
        QString stroke = part.value(QStringLiteral("stroke")).toString();
        if (!stroke.isEmpty() && stroke != "none" && (item.stroke != Item().stroke || item.width == 0)) {
            stroke = item.width == 0 ? QStringLiteral("none") : item.stroke.name();
            svg += QStringLiteral(" stroke-opacity='%1'").arg(item.stroke.alphaF());
        }
        if (!stroke.isEmpty())
            svg += QStringLiteral(" stroke=\"%1\"").arg(stroke);
        const double width = part.value(QStringLiteral("w")).toDouble(0)*item.width/1.7;
        if (width > 0)
            svg += QStringLiteral(" stroke-width=\"%1\"").arg(width);
        const QString dash = part.value(QStringLiteral("dash")).toString();
        if (!dash.isEmpty())
            svg += QStringLiteral(" stroke-dasharray=\"%1\"").arg(dash);
        svg += QStringLiteral("/>");
    }
    svg += QStringLiteral("</svg>");

    auto *renderer = new QSvgRenderer(svg.toUtf8());
    cache.insert(key, renderer);
    return renderer;
}

} // namespace

namespace {
// Segment geometry is either a line or one cubic. Keep its exact curve while
// shortening the visible shaft, leaving source endpoints and marker anchors intact.
QPainterPath shortenShaft(const QPainterPath &path, double start, double end)
{
    if (start<=0 && end<=0) return path;
    const double length=path.length();
    if (length<=start+end) return {};
    const double a=start>0?path.percentAtLength(start):0;
    const double b=end>0?path.percentAtLength(length-end):1;
    QPainterPath shaft(path.pointAtPercent(a));
    const auto last=path.pointAtPercent(b);
    if (path.elementCount()==4 && path.elementAt(1).isCurveTo()) {
        auto p=[&](int i) {const auto e=path.elementAt(i);return QPointF(e.x,e.y);};
        auto tangent=[&](double t) {
            return (1-t)*(1-t)*(p(1)-p(0))+2*t*(1-t)*(p(2)-p(1))+t*t*(p(3)-p(2));
        };
        shaft.cubicTo(shaft.currentPosition()+(b-a)*tangent(a),last-(b-a)*tangent(b),last);
    } else shaft.lineTo(last);
    return shaft;
}

double markerSetback(const QJsonObject &style, const QString &end, double capExtension)
{
    const auto marker=style.value(end).toString();
    if (marker.isEmpty() || marker=="none") return 0;
    const double length=style.value(end+"Length").toDouble(10);
    if (marker=="bar" || marker=="hook" || marker=="triangleOpen") return capExtension;
    if (marker.endsWith("Open")) return length+capExtension;
    const double join=marker=="stealth"?0.79:marker=="latex"?0.82:0.9;
    return length*join+capExtension;
}

QColor strokeColor(const Item &item,const QJsonObject &style)
{
    QColor color(style.value("stroke").toString(item.stroke.name(QColor::HexArgb)));
    color.setAlphaF(color.alphaF()*qBound(0.0,style.value("opacity").toDouble(1),1.0));
    return color;
}

void paintStroke(QPainter *painter,const Item &item,const QPainterPath &path,const QJsonObject &style)
{
    const auto color=strokeColor(item,style);
    const double width=style.value("width").toDouble(item.width);
    const QString pattern=style.value("pattern").toString();
    const QString cap=style.value("cap").toString();
    QPen pen(color,width,Qt::SolidLine,cap=="round"?Qt::RoundCap:cap=="square"?Qt::SquareCap:Qt::FlatCap);
    const auto join=style.value("join").toString(cap=="round"?"round":"miter");
    pen.setJoinStyle(join=="round"?Qt::RoundJoin:join=="bevel"?Qt::BevelJoin:Qt::MiterJoin);
    const QMap<QString,QList<qreal>> rhythms{
        {"dash",{6,4}},{"dense",{3,2}},{"loose",{6,9}},{"dot",{0.15,3}},
        {"dashdot",{7,3,1,3}},{"dashdotdot",{7,3,1,3,1,3}}};
    if (width>0 && rhythms.contains(pattern)) {
        auto rhythm=rhythms.value(pattern);
        for (auto &v : rhythm) v *= (96./72.)/width;
        pen.setDashPattern(rhythm);
    }
    if (width>0 && pattern.isEmpty() && style.contains("absoluteDash")) {
        QList<qreal> rhythm;
        for (auto value : style.value("absoluteDash").toArray()) rhythm.append(value.toDouble()/width);
        if (!rhythm.isEmpty()) pen.setDashPattern(rhythm);
    }
    const double capExtension=pen.capStyle()==Qt::FlatCap?0:width*(pattern=="double"?1.35:0.5);
    const auto shaft=shortenShaft(path,markerSetback(style,"start",capExtension),markerSetback(style,"end",capExtension));
    painter->setBrush(Qt::NoBrush);
    if (width>0 && pattern!="none") {
        if (pattern=="double") {
            QPainterPathStroker outer,inner;
            outer.setJoinStyle(pen.joinStyle());inner.setJoinStyle(pen.joinStyle());
            outer.setWidth(width*2.7);inner.setWidth(width*0.75);
            outer.setCapStyle(pen.capStyle());inner.setCapStyle(pen.capStyle());
            painter->fillPath(outer.createStroke(shaft).subtracted(inner.createStroke(shaft)),color);
        } else {
            painter->setPen(pen); painter->drawPath(shaft);
        }
    }
    for (bool start : {false,true}) {
        const auto marker=Item::markerPath(path,start,style);
        if (marker.isEmpty()) continue;
        const auto key=style.value(start?"start":"end").toString();
        if (key.endsWith("Open") || key=="bar" || key=="hook") {
            painter->setPen(QPen(color,qMax(0.75,width),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            painter->drawPath(marker);
        } else painter->fillPath(marker,color);
    }
}

void paintCutBorders(QPainter *painter,const Item &item,const QTransform &map)
{
    if (item.cutBorders.isEmpty()) return;
    auto style=item.lineStyle;
    style.remove("start");
    style.remove("end");
    style["cap"]="flat";
    // The fragment clip keeps only the inward half of a centered pen.
    style["width"]=2*style.value("width").toDouble(item.width);
    for (const auto &line:item.cutBorders) {
        QPainterPath path(map.map(line.p1()));
        path.lineTo(map.map(line.p2()));
        paintStroke(painter,item,path,style);
    }
}

// A shared cross-section partitions two adjacent flat solid strokes.
// Work in transformed coordinates, just as the native pen does.
struct Strip {
    QPointF startDir, endDir;
    QPointF a, b, c, e; // start +/- normal, end +/- normal
    QPainterPath curve;
    double radius, length;
    QColor ink;
    std::optional<QPointF> bevel;
    bool bevelRight=false;
};

void joinStrips(Strip &a,Strip &b,QPointF pivot)
{
    const double cross=a.endDir.x()*b.startDir.y()-a.endDir.y()*b.startDir.x();
    const double dot=QPointF::dotProduct(a.endDir,b.startDir);
    if (qAbs(cross)<1e-8) return;
    const double alongA=(a.radius*dot-b.radius)/cross;
    const double alongB=(a.radius-b.radius*dot)/cross;
    const auto offset=QPointF(-a.endDir.y(),a.endDir.x())*a.radius+a.endDir*alongA;
    // Avoid crossing the other end on short segments. Bevel long spikes.
    const double limit=4*qMax(a.radius,b.radius);
    if (QPointF::dotProduct(offset,offset)>limit*limit ||
        qAbs(alongA)>.49*a.length || qAbs(alongB)>.49*b.length) {
        a.bevelRight=cross>0;
        a.bevel=a.bevelRight ? b.b : b.a;
        return;
    }
    a.c=b.a=pivot+offset;
    a.e=b.b=pivot-offset;
}

// Keep Qt's cubic offset curves. Move only the four cap vertices along the
// end tangents to the shared cross-sections, leaving the centreline untouched.
QPainterPath curveInk(const Strip &s)
{
    QPainterPathStroker pen;
    pen.setWidth(2*s.radius);
    pen.setCapStyle(Qt::FlatCap);
    auto outline=pen.createStroke(s.curve);
    const auto p=s.curve.pointAtPercent(0),q=s.curve.currentPosition();
    const QPointF n(-s.startDir.y()*s.radius,s.startDir.x()*s.radius);
    const QPointF m(-s.endDir.y()*s.radius,s.endDir.x()*s.radius);
    const std::pair<QPointF,QPointF> caps[]={{p+n,s.a},{p-n,s.b},{q+m,s.c},{q-m,s.e}};
    for (int i=0;i<outline.elementCount();++i) {
        const auto el=outline.elementAt(i);
        if (el.isCurveTo() || (i && outline.elementAt(i-1).isCurveTo())) continue;
        for (const auto &[from,to]:caps) {
            if (QLineF(from,QPointF(el.x,el.y)).length()>1e-5) continue;
            outline.setElementPositionAt(i,to.x(),to.y());
            break;
        }
    }
    return outline;
}

QRectF mixedStroke(const Item &item,const QTransform &map,QPainter *painter)
{
    if (item.edges.size()<2 || item.kind==Kind::Symbol) return {};
    const auto &first=item.edges.first();
    if (std::all_of(item.edges.cbegin(),item.edges.cend(),
                    [&](const Edge &e){return e.style==first.style;})) return {};
    QVector<Strip> strips;
    strips.reserve(item.edges.size());
    int last=first.from;
    for (const auto &edge:item.edges) {
        if (last!=edge.from) return {};
        last=edge.to;
        auto style=item.lineStyle;
        for (auto it=edge.style.begin();it!=edge.style.end();++it) style[it.key()]=it.value();
        const auto pattern=style.value("pattern").toString();
        if ((!pattern.isEmpty() && pattern!="solid") || style.contains("absoluteDash") ||
            style.value("cap")=="round" || style.value("cap")=="square") return {};
        for (auto marker:{"start","end"}) {
            const auto name=style.value(marker).toString();
            if (!name.isEmpty() && name!="none") return {};
        }
        const double r=style.value("width").toDouble(item.width)/2;
        const QPointF p=map.map(item.nodes.at(edge.from)),q=map.map(item.nodes.at(edge.to));
        const auto curve=edge.curved ? map.map(item.edgePath(edge)) : QPainterPath();
        const double length=edge.curved ? curve.length() : QLineF(p,q).length();
        const auto ink=strokeColor(item,style);
        if (length<1e-8 || r<=0 || !ink.alpha()) return {};
        auto tangent=[&](bool start) -> QPointF {
            if (!edge.curved) return (q-p)/length;
            for (int i=1;i<curve.elementCount();++i) {
                const auto el=curve.elementAt(start ? i : curve.elementCount()-1-i);
                const auto v=start ? QPointF(el.x,el.y)-p : q-QPointF(el.x,el.y);
                const auto len=QLineF({},v).length();
                if (len>1e-8) return v/len;
            }
            return {};
        };
        const auto u=tangent(true),v=tangent(false);
        if (u.isNull() || v.isNull()) return {};
        const QPointF n(-u.y()*r,u.x()*r),m(-v.y()*r,v.x()*r);
        strips.append(Strip{u,v,p+n,p-n,q+m,q-m,curve,r,length,ink,{}});
        if (strips.size()>1) joinStrips(strips[strips.size()-2],strips.last(),p);
    }
    if (last==first.from) joinStrips(strips.last(),strips.first(),map.map(item.nodes.at(last)));
    QRectF bounds;
    QPainterPath run;
    run.setFillRule(Qt::WindingFill);
    for (qsizetype i=0;i<strips.size();++i) {
        const auto &s=strips.at(i);
        if (s.curve.isEmpty()) {
            run.moveTo(s.a);
            run.lineTo(s.c);
            run.lineTo(s.e);
            run.lineTo(s.b);
            run.closeSubpath();
        } else run.addPath(curveInk(s));
        if (s.bevel) {
            // The bevel triangle starts at the pivot. Extending the entire
            // end cap to the next edge would cut across the incoming strip.
            const auto pivot=(s.c+s.e)/2;
            if (QPointF::dotProduct(*s.bevel-pivot,s.endDir)>0) {
                run.moveTo(s.bevelRight ? pivot : s.c);
                run.lineTo(*s.bevel);
                run.lineTo(s.bevelRight ? s.e : pivot);
                run.closeSubpath();
            }
        }
        if (i+1<strips.size() && strips.at(i+1).ink==s.ink) continue;
        bounds=bounds.united(run.boundingRect());
        if (painter) painter->fillPath(run,s.ink);
        run.clear();
    }
    return bounds;
}

}

QRectF ArtworkRenderer::mixedStrokeBounds(const Item &item)
{
    return mixedStroke(item,item.localToScene(),nullptr);
}

void ArtworkRenderer::paintItem(QPainter *painter, const Item &item)
{
    painter->save();
    if (item.objectOpacity<1) painter->setOpacity(painter->opacity()*item.objectOpacity);
    painter->translate(item.pos);
    const auto map=QTransform::fromScale(item.flipX ? -1 : 1,1)*item.linear;

    if (!item.clip.isEmpty()) {
        QPainterPath clipPath;
        clipPath.addPolygon(map.map(QPolygonF(item.clip)));
        clipPath.closeSubpath();
        painter->setClipPath(clipPath, Qt::IntersectClip);
    }
    if (item.isSessionSymbol() && item.edges.isEmpty()) {
        painter->setWorldTransform(map,true);
        const QSizeF box = item.sessionSymbolSize();
        sessionRenderer(item)->render(painter, QRectF(QPointF(0, 0), box));
        painter->restore();
        return;
    }

    if (item.kind == Kind::Text) {
        painter->setWorldTransform(map,true);
        painter->setPen(QPen(item.stroke));
        painter->setFont(item.resolvedFont());
        const QFontMetricsF metrics(item.resolvedFont());
        const auto lines=item.text.split('\n');
        const double align=item.textAlign=="center"?.5:item.textAlign=="right"?1.:0.;
        const double widest=align>0?item.localBounds().width():0;
        double y=metrics.ascent();
        for (const auto &line:lines) {
            painter->drawText(QPointF(align*(widest-metrics.horizontalAdvance(line)),y),line);
            y+=metrics.lineSpacing()*item.lineHeight;
        }
        painter->restore();
        return;
    }

    if (item.kind == Kind::Formula) {
        painter->setWorldTransform(map,true);
        QSvgRenderer *renderer = FormulaService::instance().renderer(item.text, item.stroke, item.fontSize);
        if (renderer && renderer->isValid()) {
            const QSizeF box = renderer->viewBoxF().size().scaled(QSizeF(4000, item.fontSize * 1.55),
                                                                  Qt::KeepAspectRatio);
            renderer->render(painter, QRectF(QPointF(0, -box.height()), box));
        } else {
            // 尚未渲染完成：占位虚线框，便于定位
            QFont font(QStringLiteral("IBM Plex Mono"));
            font.setPixelSize(qMax(1.0, item.fontSize * 0.8));
            painter->setFont(font);
            painter->setPen(QPen(item.stroke));
            const QFontMetricsF metrics(font);
            painter->drawText(QPointF(0, metrics.ascent()), item.text);
        }
        painter->restore();
        return;
    }



    if (!item.edges.isEmpty()) {
        if (item.kind == Kind::Symbol) {
            int part=-1,previous=-1;
            QColor partFill;
            QPainterPath fillPath;
            for (const auto &edge : item.edges) {
                const int next=edge.style.value("part").toInt();
                if (next!=part) {
                    if (partFill.isValid())painter->fillPath(map.map(fillPath),partFill);
                    part=next;
                    partFill=QColor(edge.style.value("partFill").toString());
                    fillPath={};previous=-1;
                }
                if (previous!=edge.from) fillPath.moveTo(item.nodes.at(edge.from));
                const auto segment = item.edgePath(edge);
                if (!segment.isEmpty()) fillPath.connectPath(segment);
                previous=edge.to;
            }
            if (partFill.isValid())painter->fillPath(map.map(fillPath),partFill);
        } else if (item.isFilled()) painter->fillPath(map.map(item.localPath()),item.fill);
        if (!mixedStroke(item,map,painter).isEmpty()) {
            paintCutBorders(painter,item,map);
            painter->restore();
            return;
        }
        // Join consecutive edges only within a single contour and style.
        // Explicit markers belong to each edge and must keep their endpoints.
        for (qsizetype i=0;i<item.edges.size();) {
            const auto &first=item.edges.at(i);
            auto style=item.lineStyle;
            for (auto it=first.style.begin();it!=first.style.end();++it) style[it.key()]=it.value();
            const auto marker=[&](const QString &key) {
                const auto name=style.value(key).toString();
                return !name.isEmpty() && name!="none";
            };
            const bool join=!marker("start") && !marker("end");
            auto path=item.edgePath(first);
            int last=first.to;
            ++i;
            while (join && last!=first.from && i<item.edges.size()) {
                const auto &next=item.edges.at(i);
                if (next.from!=last || next.style!=first.style) break;
                path.connectPath(item.edgePath(next));
                last=next.to;
                ++i;
            }
            if (join && last==first.from) path.closeSubpath();
            paintStroke(painter,item,map.map(path),style);
        }
        paintCutBorders(painter,item,map);
        painter->restore();
        return;
    }
    auto path=map.map(item.localPath());
    if (item.kind==Kind::Path && item.points.size()>2 && item.points.first()==item.points.last())
        path.closeSubpath();
    if (item.isFilled()) painter->fillPath(path,item.fill);
    if (item.kind==Kind::Arrow && !item.lineStyle.contains("end")) {
        const double length=path.length();
        path=shortenShaft(path,0,qMin(13.0,length*0.32)*0.85);
    }
    paintStroke(painter,item,path,item.lineStyle);
    painter->setPen(Qt::NoPen);
    const QPainterPath ink = map.map(item.localInk());
    if (!ink.isEmpty()) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QBrush(item.stroke));
        painter->drawPath(ink);
    }
    paintCutBorders(painter,item,map);
    painter->restore();
}

// ---------------------------------------------------------------- 序列化


} // namespace trace
