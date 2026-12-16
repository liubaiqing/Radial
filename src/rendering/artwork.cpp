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

void paintStroke(QPainter *painter,const Item &item,const QPainterPath &path,const QJsonObject &style)
{
    QColor color(style.value("stroke").toString(item.stroke.name(QColor::HexArgb)));
    color.setAlphaF(color.alphaF()*qBound(0.0,style.value("opacity").toDouble(1),1.0));
    const double width=style.value("width").toDouble(item.width);
    const QString pattern=style.value("pattern").toString();
    const QString cap=style.value("cap").toString();
    QPen pen(color,width,Qt::SolidLine,cap=="round"?Qt::RoundCap:cap=="square"?Qt::SquareCap:Qt::FlatCap);
    if (item.kind==Kind::Rect) pen.setJoinStyle(cap=="round" ? Qt::RoundJoin : Qt::MiterJoin);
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

}

void ArtworkRenderer::paintItem(QPainter *painter, const Item &item)
{
    painter->save();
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
        painter->drawText(QPointF(0, metrics.ascent()), item.text);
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



    // A uniform rectangle needs a single closed stroke, including after
    // style edits materialize its four edges. Keep per-edge markers separate.
    if (item.kind==Kind::Rect && item.edges.size()<=4) {
        auto style=item.lineStyle;
        bool uniform=true;
        if (!item.edges.isEmpty()) {
            const auto &first=item.edges.first().style;
            for (const auto &edge:item.edges)
                if (edge.style!=first) uniform=false;
            for (auto it=first.begin();it!=first.end();++it) style[it.key()]=it.value();
        }
        const auto marker=[&](const QString &key) {
            const auto name=style.value(key).toString();
            return !name.isEmpty() && name!="none";
        };
        if (uniform && !marker("start") && !marker("end")) {
            const auto outline=map.map(item.localPath());
            if (item.isFilled()) painter->fillPath(outline,item.fill);
            paintStroke(painter,item,outline,style);
            paintCutBorders(painter,item,map);
            painter->restore();
            return;
        }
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
        for (const auto &edge : item.edges) {
            auto style=item.lineStyle;
            for (auto it=edge.style.begin();it!=edge.style.end();++it) style[it.key()]=it.value();
            paintStroke(painter,item,map.map(item.edgePath(edge)),style);
        }
        paintCutBorders(painter,item,map);
        painter->restore();
        return;
    }
    QPen pen(item.stroke, item.width, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin);
    painter->setPen(item.width > 0 ? pen : QPen(Qt::NoPen));
    painter->setBrush(item.isFilled() ? QBrush(item.fill) : Qt::NoBrush);
    const QPainterPath path = map.map(item.localPath());
    if (item.kind==Kind::Arrow) {
        const double length=path.length();
        painter->drawPath(shortenShaft(path,0,qMin(13.0,length*0.32)*0.85));
    } else painter->drawPath(path);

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
