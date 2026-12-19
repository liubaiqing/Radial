#include <algorithm>
#include <numbers>
#include "core/item.h"
#include "geometry/session_path.h"

#include <QFontMetricsF>
#include <QSvgRenderer>
#include <QJsonDocument>
#include <QTransform>
#include <cmath>

#include "geometry/session_symbols.h"
#include "services/formula.h"
#include "geometry/textbook.h"

namespace trace {

namespace {

// 箭头头部：以末段切线方向贴一个实心三角
QPainterPath arrowHead(const QPointF &tip, const QPointF &from, double length)
{
    const QPointF d = tip - from;
    const double norm = std::hypot(d.x(), d.y());
    if (norm < 1e-5)
        return {};
    const QPointF unit = d / norm;
    const QPointF side(-unit.y(), unit.x());
    const double len = qMin(length, norm * 0.9);
    const double half = len * 0.42;
    QPainterPath head;
    head.moveTo(tip);
    head.lineTo(tip - unit * len + side * half);
    head.lineTo(tip - unit * len - side * half);
    head.closeSubpath();
    return head;
}

} // namespace

QString kindName(Kind kind)
{
    switch (kind) {
    case Kind::Path: return QStringLiteral("path");
    case Kind::Curve: return QStringLiteral("curve");
    case Kind::Rect: return QStringLiteral("rect");
    case Kind::Ellipse: return QStringLiteral("ellipse");
    case Kind::Arrow: return QStringLiteral("arrow");
    case Kind::Text: return QStringLiteral("text");
    case Kind::Formula: return QStringLiteral("formula");
    case Kind::Symbol: return QStringLiteral("symbol");
    }
    return QStringLiteral("path");
}

Kind kindFromName(const QString &name)
{
    if (name == QLatin1String("curve")) return Kind::Curve;
    if (name == QLatin1String("rect")) return Kind::Rect;
    if (name == QLatin1String("ellipse")) return Kind::Ellipse;
    if (name == QLatin1String("arrow")) return Kind::Arrow;
    if (name == QLatin1String("text")) return Kind::Text;
    if (name == QLatin1String("formula")) return Kind::Formula;
    if (name == QLatin1String("symbol")) return Kind::Symbol;
    return Kind::Path;
}

QFont Item::resolvedFont() const
{
    QString family = QStringLiteral("Noto Sans SC");
    if (fontKey == QLatin1String("serif"))
        family = QStringLiteral("Instrument Serif");
    else if (fontKey == QLatin1String("mono"))
        family = QStringLiteral("IBM Plex Mono");
    else if (fontKey == QLatin1String("dm"))
        family = QStringLiteral("DM Sans");
    QFont font(family);
    font.setPixelSize(qMax(1.0, fontSize));
    font.setItalic(italic);
    font.setBold(bold);
    if (spacing>0) font.setLetterSpacing(QFont::AbsoluteSpacing,spacing);
    return font;
}

bool Item::isSessionSymbol() const
{
    return kind == Kind::Symbol && trace::isSessionSymbol(symbol);
}

QSizeF Item::sessionSymbolSize() const
{
    const QJsonObject entry = sessionSymbols().value(symbol).toObject();
    return QSizeF(entry.value(QStringLiteral("w")).toDouble(60) * size,
                  entry.value(QStringLiteral("h")).toDouble(55) * size);
}

QTransform Item::localToScene() const
{
    return QTransform::fromScale(flipX ? -1 : 1,1) * linear *
           QTransform::fromTranslate(pos.x(),pos.y());
}

void Item::transformInScene(const QTransform &transform)
{
    pos = transform.map(pos);
    linear *= QTransform(transform.m11(),transform.m12(),transform.m21(),transform.m22(),0,0);
}

double Item::rotationDegrees() const
{
    // Separate horizontal reflection from orientation, including legacy flipX.
    const double xDirection=linear.determinant()<0 ? -1 : 1;
    const double angle=std::atan2(-xDirection*linear.m12(),xDirection*linear.m11())*
                       180/std::numbers::pi;
    return angle>=180 ? angle-360 : angle==0 ? 0 : angle;
}

void Item::setRotationDegrees(double degrees)
{
    const double delta=std::remainder(std::remainder(degrees,360.)-rotationDegrees(),360.);
    if (std::abs(delta)<1e-10) return;
    const auto center=geometryCenter();
    QTransform transform;
    transform.translate(center.x(),center.y());
    transform.rotate(-delta);
    transform.translate(-center.x(),-center.y());
    transformInScene(transform);
}

QStringList Item::mathShapes()
{
    return {QStringLiteral("标准圆形"),QStringLiteral("普通长方形"),QStringLiteral("标准正方形"),
            QStringLiteral("普通三角形"),QStringLiteral("标准等边三角形"),QStringLiteral("标准直角三角形"),
            QStringLiteral("平行四边形"),QStringLiteral("菱形"),QStringLiteral("梯形"),
            QStringLiteral("标准直角梯形"),QStringLiteral("标准正多边形")};
}

Item Item::mathShape(const QString &name,int count)
{
    Item item;
    item.shape=name;
    item.stroke=Qt::black;
    item.fill=QColor(QStringLiteral("#E8DEF9"));
    switch (mathShapes().indexOf(name)) {
    case 0: item.kind=Kind::Ellipse; item.w=item.h=94; break;
    case 1: item.kind=Kind::Rect; item.w=116; item.h=75; break;
    case 2: item.kind=Kind::Rect; item.w=item.h=94; break;
    case 3: item.points={{32,0},{108,84},{0,84}}; break;
    case 4: item.points={{52,0},{104,52*std::sqrt(3.)},{0,52*std::sqrt(3.)}}; break;
    case 5: item.points={{0,0},{104,82},{0,82}}; break;
    case 6: item.points={{28,0},{116,0},{88,74},{0,74}}; break;
    case 7: item.points={{55,0},{110,39},{55,78},{0,39}}; break;
    case 8: item.points={{25,0},{87,0},{112,75},{0,75}}; break;
    case 9: item.points={{0,0},{83,0},{112,75},{0,75}}; break;
    case 10: item.setPolygonSides(qBound(3,count,maxPolygonSides)); break;
    default: item.shape.clear(); break;
    }
    if (item.sides==0 && !item.points.isEmpty()) item.points.append(item.points.first());
    return item;
}

bool Item::setPolygonSides(int count)
{
    if (shape!=QStringLiteral("标准正多边形") || count<3 || count>maxPolygonSides) return false;
    if (sides==count && !geometryEdited) return true;
    sides=count;
    geometryEdited=false;
    points.clear();
    edges.clear();
    nodes.clear();
    nodeModes={};
    constexpr double radius=52;
    for (int i=0;i<count;++i) {
        const double angle=2*std::numbers::pi*i/count-std::numbers::pi/2;
        points.append(radius*QPointF(std::cos(angle),std::sin(angle)));
    }
    points.append(points.first());
    return true;
}

bool Item::preservesProportions() const
{
    return clip.isEmpty() && !geometryEdited && shape.contains(QStringLiteral("标准"));
}

bool Item::isCircle() const
{
    return preservesProportions() && shape==QStringLiteral("标准圆形");
}

QPointF Item::geometryCenter() const
{
    auto path=localPath();
    if (!clip.isEmpty() && !path.isEmpty()) {
        QPainterPath region;
        region.addPolygon(QPolygonF(clip));
        region.closeSubpath();
        const auto clipped=path.intersected(region);
        if (!clipped.isEmpty()) path=clipped;
    }
    if (path.isEmpty()) return localToScene().map(localBounds().center());
    const auto origin=path.boundingRect().center();
    double area=0;
    QPointF sum;
    for (const auto &polygon:path.toSubpathPolygons()) {
        if (polygon.size()<4 || polygon.first()!=polygon.last()) continue;
        for (int i=1;i<polygon.size();++i) {
            const auto a=polygon.at(i-1)-origin,b=polygon.at(i)-origin;
            const double cross=a.x()*b.y()-b.x()*a.y();
            area+=cross;
            sum+=(a+b)*cross;
        }
    }
    return localToScene().map(std::abs(area)>1e-8 ? origin+sum/(3*area) : origin);
}

QVector<QPointF> Item::geometryHandles() const
{
    // Source-shape rods may be outside the visible portion after a cut.
    if (!clip.isEmpty()) return {};
    const auto path=localPath();
    const auto map=localToScene();
    const auto bounds=path.isEmpty() ? localBounds() : path.boundingRect();
    if (kind==Kind::Ellipse && !geometryEdited) {
        const auto horizontal=map.map(QPointF(bounds.right(),bounds.center().y()));
        if (isCircle()) return {horizontal};
        return {horizontal,map.map(QPointF(bounds.center().x(),bounds.bottom()))};
    }
    if (kind==Kind::Rect && !geometryEdited)
        return {map.map(QPointF(bounds.right(),bounds.center().y()))};
    if (!points.isEmpty() && !shape.isEmpty() && !geometryEdited) return {map.map(points.first())};
    if (!path.isEmpty()) return {map.map(path.pointAtPercent(1))};
    return {map.map(QPointF(bounds.right(),bounds.center().y()))};
}

QPainterPath Item::circularArc(QPointF start, QPointF through, QPointF end)
{
    const QPointF u = through - start, v = end - start;
    const double determinant = 2 * (u.x()*v.y() - u.y()*v.x());
    const double uu = QPointF::dotProduct(u,u), vv = QPointF::dotProduct(v,v);
    if (std::abs(determinant) <= 1e-9 * std::max(uu,vv))
        return {};
    const QPointF center = start + QPointF((uu*v.y()-vv*u.y())/determinant,
                                           (u.x()*vv-v.x()*uu)/determinant);
    const double radius = QLineF(center,start).length();
    constexpr double turn = 2 * std::numbers::pi;
    auto angle = [center](QPointF p) { return std::atan2(p.y()-center.y(),p.x()-center.x()); };
    auto ccw = [](double difference) { return std::fmod(difference + turn, turn); };
    const double first = angle(start), mid = angle(through), last = angle(end);
    const bool positive = ccw(mid-first) < ccw(last-first);
    QPainterPath path(start);
    auto append = [&](double begin, double finish, QPointF target) {
        const double sweep = positive ? ccw(finish-begin) : -ccw(begin-finish);
        const int count = std::max(1, int(std::ceil(std::abs(sweep)/(std::numbers::pi/2))));
        const double step = sweep/count, factor = 4.0/3 * radius * std::tan(step/4);
        auto tangent = [](double a) { return QPointF(-std::sin(a),std::cos(a)); };
        for (int i=0; i<count; ++i) {
            const double a=begin+i*step, b=a+step;
            const QPointF endpoint = i+1==count ? target : center+QPointF(std::cos(b),std::sin(b))*radius;
            path.cubicTo(path.currentPosition()+tangent(a)*factor, endpoint-tangent(b)*factor, endpoint);
        }
    };
    append(first,mid,through);
    append(mid,last,end);
    return path;
}

QPainterPath Item::edgePath(const Edge &edge) const
{
    const QPointF start = nodes.at(edge.from), end = nodes.at(edge.to);
    QPainterPath path(start);
    if (!edge.curved) {
        path.lineTo(end);
    } else if (edge.form == CurveForm::Quadratic) {
        path.quadTo(edge.c1,end);
    } else if (edge.form == CurveForm::Arc) {
        path = circularArc(start,edge.c1,end);
    } else if (edge.form == CurveForm::Spline) {
        const QPointF before = nodes.at(std::max(0,edge.from-1));
        const QPointF after = nodes.at(std::min(int(nodes.size())-1,edge.to+1));
        path.cubicTo(start + (end-before)/6, end - (after-start)/6,end);
    } else {
        path.cubicTo(edge.c1,edge.c2,end);
    }
    return path;
}

void Item::setOutlineField(const QString &key, const QJsonValue &value)
{
    if (key=="width") width=value.toDouble();
    else if (key=="stroke") stroke=QColor(value.toString());
    else lineStyle[key]=value;
    for (auto &edge:edges) edge.style.remove(key);
}

bool Item::ensureEdges()
{
    if (!edges.isEmpty()) return true;
    if (kind == Kind::Text || kind == Kind::Formula) return false;
    auto appendPath=[&](const QPainterPath &path,const QJsonObject &style) {
        int first=-1,previous=-1;
        auto node=[&](QPointF p) {
            if (first>=0 && QLineF(p,nodes.at(first)).length()<1e-8) return first;
            nodes.append(p);
            return int(nodes.size()-1);
        };
        for (int i=0;i<path.elementCount();++i) {
            const auto e=path.elementAt(i);
            const QPointF p(e.x,e.y);
            if (e.isMoveTo()) {
                first=-1;
                first=previous=node(p);
            } else if (previous>=0 && e.isLineTo()) {
                const int last=node(p);
                edges.append({previous,last,false,{},{},style});
                previous=last;
            } else if (previous>=0 && e.isCurveTo() && i+2<path.elementCount()) {
                const auto b=path.elementAt(++i),c=path.elementAt(++i);
                const int last=node({c.x,c.y});
                edges.append({previous,last,true,p,{b.x,b.y},style});
                previous=last;
            }
        }
    };
    if (isSessionSymbol()) {
        int index=0;
        const auto parts=sessionSymbols().value(symbol).toObject().value("parts").toArray();
        for (auto entry : parts) {
            const auto part=entry.toObject();
            const auto path=sessionPath(part.value("d").toString());
            const auto originalStroke=part.value("stroke").toString();
            const auto originalFill=part.value("fill").toString();
            const auto partWidth=part.value("w").toDouble(1);
            QJsonObject style{{"part",index++},{"width",originalStroke.isEmpty()||originalStroke=="none"?0.:partWidth*size*width/1.7},
                              {"stroke",stroke==Item{}.stroke?originalStroke:stroke.name(QColor::HexArgb)},
                              {"partFill",isFilled() && !originalFill.isEmpty() && originalFill!="none"?fill.name(QColor::HexArgb):originalFill}};
            if (part.contains("dash")) {
                QJsonArray rhythm;
                for (const auto &value : part.value("dash").toString().split(' ',Qt::SkipEmptyParts))
                    rhythm.append(value.toDouble()*size);
                style["absoluteDash"]=rhythm;
            }
            appendPath(QTransform::fromScale(size,size).map(path),style);
        }
    } else if (kind == Kind::Symbol) {
        int index=0;
        const auto parts=masters().value(symbol).toObject().value("parts").toArray();
        for (auto part : parts) {
            QPainterPath outline,ink;
            readMasters(QJsonArray{part},size,outline,ink);
            const auto color=!ink.isEmpty()?stroke:fill;
            appendPath(outline,{{"part",index++},{"partFill",color.name(QColor::HexArgb)}});
        }
    } else appendPath(localPath(),{});
    if (kind == Kind::Arrow && !edges.isEmpty() && !lineStyle.contains("end")) {
        const double length=qMin(13.0,edgePath(edges.last()).length()*0.32);
        lineStyle["end"] = "triangle";
        lineStyle["endLength"] = length;
        lineStyle["endWidth"] = length*0.84;
    }
    return !edges.isEmpty();
}

QPainterPath Item::markerPath(const QPainterPath &path, bool start, const QJsonObject &style)
{
    const QString key = start ? "start" : "end";
    const auto shape = style.value(key).toString();
    if (shape.isEmpty() || shape == "none" || path.elementCount()<2) return {};
    const auto tip = path.pointAtPercent(start?0:1);
    const auto in = path.pointAtPercent(start?0.001:0.999)-tip;
    const double len = std::hypot(in.x(),in.y());
    if (len < 1e-8) return {};
    const auto u = in / len;
    const auto v = QPointF(-u.y(),u.x());
    const double l = style.value(key+"Length").toDouble(10);
    const double w = style.value(key+"Width").toDouble(7)/2;
    auto p = [&](double x,double y){return tip+x*u+y*v;};
    QPainterPath result;
    if (shape == "circle" || shape == "circleOpen") {
        result.addEllipse(p(l/2,0),w,w);
    } else if (shape == "bar") {
        result.moveTo(p(0,w)); result.lineTo(p(0,-w));
    } else if (shape == "square" || shape == "squareOpen") {
        result.addPolygon(QPolygonF{p(0,w),p(l,w),p(l,-w),p(0,-w),p(0,w)});
    } else if (shape == "diamond" || shape == "diamondOpen") {
        result.addPolygon(QPolygonF{tip,p(l/2,w),p(l,0),p(l/2,-w),tip});
    } else {
        result.moveTo(p(l,w));result.lineTo(tip);result.lineTo(p(l,-w));
        if (shape == "stealth") result.lineTo(p(l*0.68,0));
        if (shape == "latex") result.quadTo(p(l*0.55,0),p(l,w));
        if (shape == "triangle" || shape == "triangleOpen" || shape == "stealth" || shape == "latex")
            result.closeSubpath();
    }
    return result;
}

QPainterPath Item::localPath() const
{
    QPainterPath path;
    if (!edges.isEmpty()) {
        int previous = -1;
        int first = -1;
        for (const auto &e : edges) {
            const auto segment = edgePath(e);
            if (previous != e.from) {
                // connectPath replaces a lone moveTo and would bridge a real gap.
                path.addPath(segment);
                first=e.from;
            } else if (!segment.isEmpty()) path.connectPath(segment);
            if (e.to == first) { path.closeSubpath();previous=-1; }
            else previous=e.to;
        }
        return path;
    }
    if (isSessionSymbol()) {
        // 会话元件按整块矩形参与命中与包围盒，实际绘制走 QSvgRenderer
        const QSizeF box = sessionSymbolSize();
        path.addRect(QRectF(0, 0, box.width(), box.height()));
        return path;
    }
    switch (kind) {
    case Kind::Path: {
        QPolygonF poly = points;
        if (poly.size() < 2)
            poly = {QPointF(0, 0), QPointF(60, 0)};
        path.addPolygon(poly);
        break;
    }
    case Kind::Curve: {
        const QPointF end = points.isEmpty() ? QPointF(80, 0) : points.first();
        path.moveTo(0, 0);
        path.quadTo(ctrl, end);
        break;
    }
    case Kind::Rect:
        if (cornerRadius>0) path.addRoundedRect(QRectF(0,0,w,h),cornerRadius,cornerRadius);
        else path.addRect(QRectF(0, 0, w, h));
        break;
    case Kind::Ellipse:
        path.addEllipse(QRectF(0, 0, w, h));
        break;
    case Kind::Arrow: {
        const QPointF a = points.size() > 0 ? points.at(0) : QPointF(0, 0);
        const QPointF b = points.size() > 1 ? points.at(1) : QPointF(120, 0);
        path.moveTo(a);
        path.lineTo(b);
        break;
    }
    case Kind::Symbol: {
        const QJsonObject master = masters().value(symbol).toObject();
        QPainterPath ink;
        readMasters(master.value(QStringLiteral("parts")).toArray(), size, path, ink);
        path.addPath(ink);
        break;
    }
    case Kind::Text:
    case Kind::Formula:
        break;
    }
    return path;
}

QPainterPath Item::localInk() const
{
    QPainterPath ink;
    if (kind == Kind::Symbol) {
        QPainterPath outline;
        const QJsonObject master = masters().value(symbol).toObject();
        readMasters(master.value(QStringLiteral("parts")).toArray(), size, outline, ink);
    } else if (kind == Kind::Arrow) {
        const QPointF a = points.size() > 0 ? points.at(0) : QPointF(0, 0);
        const QPointF b = points.size() > 1 ? points.at(1) : QPointF(120, 0);
        const double len = std::hypot(b.x() - a.x(), b.y() - a.y());
        ink = arrowHead(b, a, qMin(13.0, len * 0.32));

    }
    return ink;
}

QPainterPath Item::scenePath() const
{
    return localToScene().map(localPath());
}

static QRectF expandForStroke(const QRectF &rect, double width)
{
    const double pad = width / 2 + 1;
    return rect.adjusted(-pad, -pad, pad, pad);
}

QRectF Item::localBounds() const
{
    if (kind == Kind::Formula) {
        QSvgRenderer *renderer = FormulaService::instance().renderer(text, stroke, fontSize);
        if (renderer && renderer->isValid()) {
            const QSizeF box = renderer->viewBoxF().size().scaled(QSizeF(4000, fontSize * 1.55),
                                                                  Qt::KeepAspectRatio);
            return QRectF(0, -box.height(), box.width(), box.height());
        }
    }
    if (kind == Kind::Text || kind == Kind::Formula) {
        const QFontMetricsF metrics(resolvedFont());
        if (kind==Kind::Text) {
            const auto lines=text.split('\n');
            double widest=1;
            for (const auto &line:lines) widest=qMax(widest,metrics.horizontalAdvance(line));
            return QRectF(0,0,widest,metrics.height()+(lines.size()-1)*metrics.lineSpacing()*lineHeight);
        }
        const QRectF rect = metrics.boundingRect(QRectF(0, 0, 100000, 100000), Qt::AlignLeft | Qt::AlignTop, text.isEmpty() ? QStringLiteral(" ") : text);
        return QRectF(0, 0, qMax(1.0, rect.width()), qMax(1.0, metrics.height()));
    }
    QRectF bounds = expandForStroke(localPath().boundingRect(),width);
    if (kind==Kind::Arrow && edges.isEmpty()) {
        const auto arrow=localInk();
        if (!arrow.isEmpty()) bounds=bounds.united(arrow.boundingRect());
    }
    for (const auto &e : edges) {
        auto style=lineStyle;
        for (auto it=e.style.begin();it!=e.style.end();++it) style[it.key()]=it.value();
        const auto path=edgePath(e);
        const double strokeWidth=style.value("width").toDouble(width);
        bounds=bounds.united(expandForStroke(path.boundingRect(),
                            style.value("pattern").toString()=="double"?strokeWidth*2.7:strokeWidth));
        for (bool start : {false,true}) {
            const auto marker=markerPath(path,start,style);
            if (!marker.isEmpty()) bounds=bounds.united(marker.boundingRect().adjusted(-1,-1,1,1));
        }
    }
    return bounds;
}

QRectF Item::sceneBounds() const
{
    if (!linear.isIdentity() && kind!=Kind::Text && kind!=Kind::Formula) {
        const auto path=scenePath();
        QRectF bounds=expandForStroke(path.boundingRect(),width);
        const auto transform=localToScene();
        for (const auto &edge:edges) {
            auto style=lineStyle;
            for (auto it=edge.style.begin();it!=edge.style.end();++it) style[it.key()]=it.value();
            const auto segment=transform.map(edgePath(edge));
            const double thickness=style.value("width").toDouble(width);
            bounds=bounds.united(expandForStroke(segment.boundingRect(),
                style.value("pattern").toString()=="double" ? thickness*2.7 : thickness));
            for (bool start:{false,true}) {
                const auto marker=markerPath(segment,start,style);
                if (!marker.isEmpty()) bounds=bounds.united(marker.boundingRect().adjusted(-1,-1,1,1));
            }
        }
        if (kind==Kind::Arrow && edges.isEmpty())
            bounds=bounds.united(transform.map(localInk()).boundingRect());
        return bounds;
    }
    const QRectF local = localBounds();
    return localToScene().mapRect(local);
}

// Match the property panel's geometric dimensions. Selection bounds include
// constant screen/pen padding, which must not enter the resize ratio.
QRectF Item::fragmentDimensions() const
{
    QPainterPath mask;
    mask.addPolygon(QPolygonF(clip));
    mask.closeSubpath();
    const auto map=localToScene();
    auto path=localPath();
    if (isLinework() || kind==Kind::Symbol) {
        QPainterPathStroker stroker;
        stroker.setWidth(qMax(0.001,width));
        path=stroker.createStroke(path);
    }
    const auto bounds=map.map(path.intersected(mask)).boundingRect();
    return bounds.isEmpty() ? map.map(QPolygonF(clip)).boundingRect() : bounds;
}

QRectF Item::selectionBounds() const
{
    if (clip.isEmpty())
        return sceneBounds();

    // 切割后的裁剪域可能远大于图形本身，取与图形包围盒的交集
    QRectF clipBox;
    for (const QPointF &point : clip)
        clipBox = clipBox.isNull() ? QRectF(point, QSizeF(0.01, 0.01)) : clipBox.united(QRectF(point, QSizeF(0.01, 0.01)));

    const QRectF full=sceneBounds();
    const QRectF clipped=full.intersected(localToScene().map(QPolygonF(clip)).boundingRect());
    return clipped.isEmpty() ? full : clipped;
}

QString Item::label() const
{
    if (!name.isEmpty()) return name;
    if (!shape.isEmpty()) {
        if (!clip.isEmpty()) return QString(shape).remove(QStringLiteral("标准"))+QStringLiteral("切片");
        return shape;
    }
    if (kind == Kind::Symbol)
        return symbol.isEmpty() ? QStringLiteral("元件") : symbol;
    if (kind == Kind::Text || kind == Kind::Formula)
        return text.isEmpty() ? QStringLiteral("文字") : text.left(12);
    switch (kind) {
    case Kind::Rect: return QStringLiteral("矩形");
    case Kind::Ellipse: return QStringLiteral("椭圆");
    case Kind::Arrow: return QStringLiteral("箭头");
    case Kind::Curve: return QStringLiteral("曲线");
    default: return QStringLiteral("路径");
    }
}

QJsonObject Item::toJson(bool withSelection) const
{
    QJsonObject object;
    object[QStringLiteral("id")] = id;
    if (cornerRadius>0) object["cornerRadius"]=cornerRadius;
    if (lineHeight!=1) object["lineHeight"]=lineHeight;
    if (textAlign!="left") object["textAlign"]=textAlign;
    if (objectOpacity<1) object["objectOpacity"]=objectOpacity;
    if (bold) object["bold"]=true;
    object[QStringLiteral("type")] = kindName(kind);
    object[QStringLiteral("x")] = pos.x();
    object[QStringLiteral("y")] = pos.y();
    if (!linear.isIdentity()) object["linear"]=QJsonArray{linear.m11(),linear.m12(),linear.m21(),linear.m22()};
    if (!shape.isEmpty()) object["shape"]=shape;
    if (sides>=3) object["sides"]=sides;
    if (geometryEdited) object["geometryEdited"]=true;
    if (kind == Kind::Rect || kind == Kind::Ellipse) {
        object[QStringLiteral("w")] = w;
        object[QStringLiteral("h")] = h;
    }
    if (!points.isEmpty()) {
        QJsonArray array;
        for (const QPointF &point : points)
            array.append(QJsonArray{point.x(), point.y()});
        object[QStringLiteral("points")] = array;
    }
    if (kind == Kind::Curve)
        object[QStringLiteral("quad")] = QJsonArray{ctrl.x(), ctrl.y()};
    if (kind == Kind::Symbol) {
        object[QStringLiteral("symbol")] = symbol;
        object[QStringLiteral("size")] = size;
        if (!qFuzzyCompare(cap, 12.0) || !qFuzzyCompare(height, 100.0) || !qFuzzyCompare(opening, 32.0)
            || expression != QLatin1String("sin(x)") || xmin != -5 || xmax != 5) {
            object[QStringLiteral("cap")] = cap;
            object[QStringLiteral("height")] = height;
            object[QStringLiteral("opening")] = opening;
            object[QStringLiteral("expression")] = expression;
            object[QStringLiteral("xmin")] = xmin;
            object[QStringLiteral("xmax")] = xmax;
        }
    }
    if (!text.isEmpty())
        object[QStringLiteral("text")] = text;
    if (kind == Kind::Text || kind == Kind::Formula) {
        object[QStringLiteral("font")] = fontKey;
        object[QStringLiteral("size")] = fontSize;
        if (italic)
            object[QStringLiteral("italic")] = true;
        if (spacing > 0)
            object[QStringLiteral("spacing")] = spacing;
    }
    object[QStringLiteral("stroke")] = stroke.name(QColor::HexArgb);
    if (!lineStyle.isEmpty()) object["lineStyle"] = lineStyle;
    if (!edges.isEmpty()) {
        QJsonArray vertices, segments;
        for (const auto &node : nodes) vertices.append(QJsonArray{node.x(),node.y()});
        for (const auto &edge : edges) {
            QJsonObject value{{"from",edge.from},{"to",edge.to},{"style",edge.style}};
            if (edge.form == CurveForm::Quadratic || edge.form == CurveForm::Arc)
                value[edge.form == CurveForm::Arc ? "arc" : "quadratic"] = QJsonArray{edge.c1.x(),edge.c1.y()};
            else if (edge.form == CurveForm::Spline)
                value["spline"] = true;
            else if (edge.curved)
                value["cubic"]=QJsonArray{edge.c1.x(),edge.c1.y(),edge.c2.x(),edge.c2.y()};
            segments.append(value);
        }
        object["nodes"]=vertices;
        if (!nodeModes.isEmpty()) object["nodeModes"]=nodeModes;
        object["edges"]=segments;
    }
    if (hasFill())
        object[QStringLiteral("fill")] = fill.name(QColor::HexArgb);
    object[QStringLiteral("width")] = width;
    if (flipX)
        object[QStringLiteral("flip")] = true;
    object[QStringLiteral("z")] = z;
    if (!group.isEmpty())
        object[QStringLiteral("group")] = group;
    if (!name.isEmpty()) object["name"]=name;
    if (hidden) object["hidden"]=true;
    if (locked) object["locked"]=true;
    if (!clip.isEmpty()) {
        QJsonArray array;
        for (const QPointF &point : clip)
            array.append(QJsonArray{point.x(), point.y()});
        object[QStringLiteral("clip")] = array;
        if (!cutBorders.isEmpty()) {
            QJsonArray borders;
            for (const auto &line:cutBorders)
                borders.append(QJsonArray{line.x1(),line.y1(),line.x2(),line.y2()});
            object["cutBorders"]=borders;
        }
    }
    if (!startId.isEmpty() || !endId.isEmpty()) {
        object[QStringLiteral("startId")] = startId;
        object[QStringLiteral("endId")] = endId;
        object[QStringLiteral("startAnchor")] = QJsonArray{startAnchor.x(), startAnchor.y()};
        object[QStringLiteral("endAnchor")] = QJsonArray{endAnchor.x(), endAnchor.y()};
    }
    if (withSelection)
        object[QStringLiteral("selected")] = selected;
    return object;
}

Item Item::fromJson(const QJsonObject &object)
{
    Item item;
    item.name=object.value("name").toString();
    item.hidden=object.value("hidden").toBool();
    item.locked=object.value("locked").toBool();
    item.id = object.value(QStringLiteral("id")).toString();
    const QString type = object.value(QStringLiteral("type")).toString();
    if (masters().contains(type)) {
        item.kind = Kind::Symbol;
        item.symbol = type;
    } else {
        item.kind = kindFromName(type);
        item.symbol = object.value(QStringLiteral("symbol")).toString();
    }
    item.pos = QPointF(object.value(QStringLiteral("x")).toDouble(),
                       object.value(QStringLiteral("y")).toDouble());
    const auto matrix=object.value("linear").toArray();
    if (matrix.size()==4 && std::all_of(matrix.begin(),matrix.end(),[](const QJsonValue &v){return v.isDouble();})) {
        const QTransform candidate(matrix[0].toDouble(),matrix[1].toDouble(),matrix[2].toDouble(),matrix[3].toDouble(),0,0);
        if (candidate.isInvertible()) item.linear=candidate;
    }
    const auto shape=object.value("shape").toString();
    if (mathShapes().contains(shape)) item.shape=shape;
    item.geometryEdited=object.value("geometryEdited").toBool();
    const int sides=object.value("sides").toInt();
    if (item.shape==QStringLiteral("标准正多边形") && sides>=3 && sides<=maxPolygonSides)
        item.sides=sides;
    item.w = object.value(QStringLiteral("w")).toDouble();
    item.h = object.value(QStringLiteral("h")).toDouble();
    for (const QJsonValue &value : object.value(QStringLiteral("points")).toArray()) {
        const QJsonArray pair = value.toArray();
        if (pair.size() == 2)
            item.points.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
    }
    const QJsonArray quad = object.value(QStringLiteral("quad")).toArray();
    if (quad.size() == 2)
        item.ctrl = QPointF(quad.at(0).toDouble(), quad.at(1).toDouble());
    item.size = object.value(QStringLiteral("size")).toDouble(1.0);
    item.text = object.value(QStringLiteral("text")).toString();
    item.fontKey = object.value(QStringLiteral("font")).toString(QStringLiteral("sans"));
    item.fontSize = object.value(QStringLiteral("size")).toDouble(20.0);
    item.bold=object.value("bold").toBool();
    item.objectOpacity=qBound(0.,object.value("objectOpacity").toDouble(1),1.);
    item.cornerRadius=qMax(0.,object["cornerRadius"].toDouble());
    item.lineHeight=qBound(0.5,object["lineHeight"].toDouble(1),10.);
    item.textAlign=object["textAlign"].toString("left");
    item.italic = object.value(QStringLiteral("italic")).toBool();
    item.spacing = object.value(QStringLiteral("spacing")).toDouble();
    if (object.contains(QStringLiteral("stroke")))
        item.stroke = QColor(object.value(QStringLiteral("stroke")).toString());
    if (object.contains(QStringLiteral("fill")))
        item.fill = QColor(object.value(QStringLiteral("fill")).toString());
    item.transparentFill=object.contains("fill") && item.fill.isValid() && !item.isFilled();
    item.width = object.value(QStringLiteral("width")).toDouble(1.7);
    item.flipX = object.value(QStringLiteral("flip")).toBool();
    item.z = object.value(QStringLiteral("z")).toInt();
    item.group = object.value(QStringLiteral("group")).toString();
    for (const QJsonValue &value : object.value(QStringLiteral("clip")).toArray()) {
        const QJsonArray pair = value.toArray();
        if (pair.size() == 2)
            item.clip.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
    }
    if (!item.clip.isEmpty()) {
        for (const auto &entry:object.value("cutBorders").toArray()) {
            const auto a=entry.toArray();
            if (a.size()!=4 || !a[0].isDouble() || !a[1].isDouble() || !a[2].isDouble() || !a[3].isDouble()) continue;
            item.cutBorders.append(QLineF(a[0].toDouble(),a[1].toDouble(),a[2].toDouble(),a[3].toDouble()));
        }
    }
    item.cap = object.value(QStringLiteral("cap")).toDouble(12.0);
    item.height = object.value(QStringLiteral("height")).toDouble(100.0);
    item.opening = object.value(QStringLiteral("opening")).toDouble(32.0);
    item.expression = object.value(QStringLiteral("expression")).toString(QStringLiteral("sin(x)"));
    item.xmin = object.value(QStringLiteral("xmin")).toDouble(-5.0);
    item.xmax = object.value(QStringLiteral("xmax")).toDouble(5.0);
    item.startId = object.value(QStringLiteral("startId")).toString();
    item.endId = object.value(QStringLiteral("endId")).toString();
    const QJsonArray start = object.value(QStringLiteral("startAnchor")).toArray();
    if (start.size() == 2)
        item.startAnchor = QPointF(start.at(0).toDouble(), start.at(1).toDouble());
    const QJsonArray end = object.value(QStringLiteral("endAnchor")).toArray();
    if (end.size() == 2)
        item.endAnchor = QPointF(end.at(0).toDouble(), end.at(1).toDouble());
    item.lineStyle = object.value("lineStyle").toObject();
    item.nodeModes = object.value("nodeModes").toObject();
    for (const auto &value : object.value("nodes").toArray()) {
        const auto p=value.toArray();
        item.nodes.append({p.at(0).toDouble(),p.at(1).toDouble()});
    }
    for (const auto &value : object.value("edges").toArray()) {
        const auto e=value.toObject();
        const int a=e.value("from").toInt(-1), b=e.value("to").toInt(-1);
        if (a<0 || b<0 || a>=item.nodes.size() || b>=item.nodes.size()) continue;
        const auto c=e.value("cubic").toArray();
        Edge edge{a,b,c.size()==4,{c.at(0).toDouble(),c.at(1).toDouble()},
                  {c.at(2).toDouble(),c.at(3).toDouble()},e.value("style").toObject()};
        const auto arc = e.value("arc").toArray();
        const auto quad = e.value("quadratic").toArray();
        if (arc.size()==2 || quad.size()==2) {
            const auto &point = arc.size()==2 ? arc : quad;
            edge.form = arc.size()==2 ? CurveForm::Arc : CurveForm::Quadratic;
            edge.c1 = {point.at(0).toDouble(),point.at(1).toDouble()};
            edge.curved = true;
        } else if (e.value("spline").toBool()) {
            edge.form = CurveForm::Spline;
            edge.curved = true;
        }
        item.edges.append(edge);
    }
    item.selected = object.value(QStringLiteral("selected")).toBool();
    return item;
}

} // namespace trace
