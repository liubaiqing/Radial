#include "geometry/lineparameters.h"
#include "qmlapi/backend.h"
#include "commands/registry.h"
#include "geometry/textbook.h"
#include "geometry/session_symbols.h"
#include "branding.h"
#include <QJsonArray>
#include <QLineF>
#include <QFileInfo>
namespace trace {
namespace {
bool applyFields(Item &item, const QVariantMap &request)
{
    if (request.contains("textAlign")) {
        item.textAlign=request["textAlign"].toString();
        if (!QStringList{"left","center","right"}.contains(item.textAlign)) return false;
    }
    if (request.contains("lineHeight")) {
        bool ok=false;
        item.lineHeight=request["lineHeight"].toDouble(&ok);
        if (!ok || !qIsFinite(item.lineHeight) || item.lineHeight<0.5 || item.lineHeight>10) return false;
    }
    if (request.contains("bold")) {
        if (request["bold"].typeId()!=QMetaType::Bool) return false;
        item.bold=request["bold"].toBool();
    }
    if (request.contains("objectOpacity")) {
        bool ok=false;
        const auto value=request["objectOpacity"].toDouble(&ok);
        if (!ok || !qIsFinite(value) || value<0 || value>1 || request["objectOpacity"].typeId()==QMetaType::Bool) return false;
        item.objectOpacity=value;
    }
    if (!item.edges.isEmpty() || !item.clip.isEmpty()) {
        const double w=request.value("w",item.w).toDouble();
        const double h=request.value("h",item.h).toDouble();
        const double size=request.value("size",item.size).toDouble();
        const double sx=(item.w>0?w/item.w:1)*(item.kind==Kind::Symbol && item.size>0?size/item.size:1);
        const double sy=(item.h>0?h/item.h:1)*(item.kind==Kind::Symbol && item.size>0?size/item.size:1);
        if (qIsFinite(sx) && qIsFinite(sy) && sx>0 && sy>0 && (sx!=1 || sy!=1)) {
            const auto map=QTransform::fromScale(sx,sy);
            for (auto &p:item.clip) p=map.map(p);
            for (auto &line:item.cutBorders) line=map.map(line);
            for (auto &p:item.nodes) p=map.map(p);
            for (auto &edge:item.edges) {edge.c1=map.map(edge.c1);edge.c2=map.map(edge.c2);}
        }
    }
    if (request.contains(QStringLiteral("x")))
        item.pos.setX(request.value(QStringLiteral("x")).toDouble());
    if (request.contains(QStringLiteral("y")))
        item.pos.setY(request.value(QStringLiteral("y")).toDouble());
    if (request.contains(QStringLiteral("w")))
        item.w = request.value(QStringLiteral("w")).toDouble();
    if (request.contains(QStringLiteral("h")))
        item.h = request.value(QStringLiteral("h")).toDouble();
    if (request.contains("cornerRadius") || (item.cornerRadius>0 && item.canRound() &&
            (request.contains("w") || request.contains("h")))) {
        bool ok=false;
        const double radius=request.value("cornerRadius",item.cornerRadius).toDouble(&ok);
        if (!item.canRound() || !ok || !qIsFinite(radius) || radius<0) return false;
        item.cornerRadius=qMin(radius,qMin(item.w,item.h)/2);
        item.edges.clear();
        item.nodes.clear();
    }
    if (request.contains(QStringLiteral("points"))) {
        item.points.clear();
        for (const QVariant &value : request.value(QStringLiteral("points")).toList()) {
            const QVariantList pair = value.toList();
            if (pair.size() == 2)
                item.points.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
        }
    }
    if (request.contains(QStringLiteral("quad"))) {
        const QVariantList pair = request.value(QStringLiteral("quad")).toList();
        if (pair.size() == 2)
            item.ctrl = QPointF(pair.at(0).toDouble(), pair.at(1).toDouble());
    }
    if (request.contains(QStringLiteral("text")))
        item.text = request.value(QStringLiteral("text")).toString();
    if (request.contains(QStringLiteral("size"))) {
        const double value = request.value(QStringLiteral("size")).toDouble();
        if (item.kind == Kind::Text || item.kind == Kind::Formula)
            item.fontSize = value;
        else
            item.size = value;
    }
    if (request.contains(QStringLiteral("mode"))) {
        const QString mode = request.value(QStringLiteral("mode")).toString();
        if (mode == QLatin1String("formula"))
            item.kind = Kind::Formula;
        else if (mode == QLatin1String("text"))
            item.kind = Kind::Text;
    }
    if (request.contains(QStringLiteral("font")))
        item.fontKey = request.value(QStringLiteral("font")).toString();
    if (request.contains(QStringLiteral("italic")))
        item.italic = request.value(QStringLiteral("italic")).toBool();
    if (request.contains("spacing")) {
        bool ok=false;
        item.spacing=request["spacing"].toDouble(&ok);
        if (!ok || !qIsFinite(item.spacing) || item.spacing<0 || item.spacing>10000) return false;
    }
    if (request.contains(QStringLiteral("stroke")))
        item.setOutlineField("stroke",request.value(QStringLiteral("stroke")).toString());
    if (request.contains(QStringLiteral("fill"))) {
        const QString fill = request.value(QStringLiteral("fill")).toString();
        item.fill = (fill.isEmpty() || fill == QLatin1String("none")) ? QColor(Qt::transparent) : QColor(fill);
    }
    if (request.contains("fill"))
        item.transparentFill=item.fill.isValid() && !item.isFilled() && request["fill"].toString().startsWith('#');
    if (request.contains("fillColor")) {
        QColor rgb(request["fillColor"].toString());
        if (!rgb.isValid()) return false;
        rgb.setAlphaF(item.hasFill()?item.fill.alphaF():1.);
        item.fill=rgb;
        item.transparentFill=!item.isFilled();
    }
    if (request.contains("fillOpacity")) {
        bool ok=false;
        const double v=request["fillOpacity"].toDouble(&ok);
        if (!item.hasFill() || !ok || !qIsFinite(v) || v<0 || v>1) return false;
        item.fill.setAlphaF(v);
        item.transparentFill=!item.isFilled();
    }
    if (request.contains(QStringLiteral("width")))
        item.setOutlineField("width",qBound(0.0, request.value(QStringLiteral("width")).toDouble(), 40.0));
    if (request.contains(QStringLiteral("flip")))
        item.flipX = request.value(QStringLiteral("flip")).toBool();
    if (request.contains(QStringLiteral("z")))
        item.z = request.value(QStringLiteral("z")).toInt();
    if (request.contains(QStringLiteral("group")))
        item.group = request.value(QStringLiteral("group")).toString();
    auto anchor=[&](const QString &key,QPointF &dest) {
        const auto pair=request[key].toList();
        if (pair.size()==2) dest={pair[0].toDouble(),pair[1].toDouble()};
    };
    anchor("startAnchor",item.startAnchor);
    anchor("endAnchor",item.endAnchor);
    if (request.contains(QStringLiteral("startId")))
        item.startId = request.value(QStringLiteral("startId")).toString();
    if (request.contains(QStringLiteral("endId")))
        item.endId = request.value(QStringLiteral("endId")).toString();
    return true;
}

bool readPoints(const QVariant &input,QPolygonF &out)
{
    if (input.typeId()!=QMetaType::QVariantList) return false;
    for (const auto &value:input.toList()) {
        const auto pair=value.toList();
        if (pair.size()!=2) return false;
        bool xOk=false,yOk=false;
        const double x=pair[0].toDouble(&xOk),y=pair[1].toDouble(&yOk);
        if (!xOk || !yOk || !qIsFinite(x) || !qIsFinite(y)) return false;
        out.append({x,y});
    }
    return true;
}

QVariantMap invalid(const QString &error) { return {{"ok",false},{"error",error}}; }
}

QVariantMap Backend::applyAdd(const QVariantMap &request)
{
    const QString type = request.value(QStringLiteral("type")).toString();
    Item item;
    const auto shape=request.value("symbol",type).toString();
    if (Item::mathShapes().contains(shape)) {
        const auto sides=request.value("sides",5).toDouble();
        if (!(sides>=3 && sides<=Item::maxPolygonSides && int(sides)==sides))
            return invalid("正多边形需要 3–256 条边");
        item=Item::mathShape(shape,int(sides));
    } else if (masters().contains(type) || isSessionSymbol(type)) {
        item.kind = Kind::Symbol;
        item.symbol = type;
    } else if (request.contains(QStringLiteral("symbol"))) {
        item.kind = Kind::Symbol;
        item.symbol = request.value(QStringLiteral("symbol")).toString();
    } else {
        if (!QStringList{"path","line","pen","curve","rect","ellipse","arrow","text","formula","symbol"}.contains(type))
            return invalid("不支持的图形或元件："+type);
        item.kind = kindFromName(type);
    }
    if (item.kind == Kind::Symbol && !masters().contains(item.symbol) && !isSessionSymbol(item.symbol))
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("缺少元件名或元件不存在")}};

    item.id = request.value(QStringLiteral("id")).toString();
    if (!item.id.isEmpty() && m_project.m_document.hasLayer(item.id))
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("重复的对象 ID")}};

    QPolygonF points;
    if (request.contains("points") && !readPoints(request["points"],points))
        return invalid("points 需要二维坐标数组");
    if (type=="curve" && request.contains("form")) {
        const auto form=request["form"].toString();
        const bool paired=form=="quadratic" || form=="arc";
        QPolygonF handles;
        if ((!paired && form!="spline" && form!="cubic") || points.size()<2 ||
            (paired && points.size()%2==0) ||
            (request.contains("handles") && (form!="cubic" || !readPoints(request["handles"],handles) ||
                                            handles.size()!=points.size())))
            return invalid("曲线类型、锚点数或切线向量无效");
        if (item.kind!=Kind::Curve) return invalid("曲线不能指定元件");
        const auto offset=points.first();
        const auto result=DrawingTools::curveItem(form=="quadratic"?"curve":form,points,handles);
        if (!result || result->edges.size()!=(paired ? points.size()/2 : points.size()-1))
            return invalid("无法生成完整曲线，请检查圆弧是否共线");
        item.nodes=result->nodes;
        item.edges=result->edges;
        item.nodeModes=result->nodeModes;
        for (auto &node:item.nodes) node+=offset;
        for (auto &edge:item.edges) { edge.c1+=offset; edge.c2+=offset; }
    }
    DrawingTools::applyDefaultStyle(item);
    auto fields=request;
    if (!item.edges.isEmpty()) fields.remove("points");
    if (!applyFields(item,fields)) return invalid("文字样式或图形不透明度无效");
    if (item.preservesProportions() && item.kind!=Kind::Path && (fields.contains("w") || fields.contains("h"))) {
        const auto size=fields.contains("w") ? item.w : item.h;
        if (size<=0) return invalid("尺寸必须大于零");
        item.w=item.h=size;
    }
    if (fields.contains("rotation")) {
        bool ok=false;
        const auto degrees=fields["rotation"].toDouble(&ok);
        if (!ok || !qIsFinite(degrees)) return invalid("旋转角度无效");
        item.setRotationDegrees(degrees);
    }
    return {{"ok", true}, {"id", insertSelectedItem(std::move(item))}};
}

QString Backend::insertSelectedItem(Item item)
{
    const QString id = m_project.m_document.add(std::move(item)).id;
    m_project.m_document.setSelection({id});
    return id;
}

void Backend::addDrawnItem(Item item)
{
    const QString id = insertSelectedItem(std::move(item));
    publishAddition(id);
}

void Backend::publishAddition(const QString &id)
{
    setHint(QStringLiteral("已添加 %1").arg(id));
    m_project.m_document.refreshZ();
    m_project.m_document.pushAppendState(id);
    emit changed();
}

QVariantMap Backend::applyUpdate(const QVariantMap &request)
{
    const QString id = request.value(QStringLiteral("id")).toString();
    Item *item = m_project.m_document.find(id);
    if (!item)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("未知对象 ID：%1").arg(id)}};
    auto fields=request;
    auto next=*item;
    double rotation=0;
    if (fields.contains("rotation")) {
        bool valid=false;
        rotation=fields.value("rotation").toDouble(&valid);
        if (!valid || !qIsFinite(rotation))
            return {{"ok",false},{"error",QStringLiteral("请输入有效的旋转角度")}};
    }
    if (fields.contains("sides")) {
        bool valid=false;
        const double sides=fields.value("sides").toDouble(&valid);
        if (!valid || !qIsFinite(sides) || sides<3 || sides>Item::maxPolygonSides ||
            sides!=int(sides) || !next.setPolygonSides(int(sides)))
            return {{"ok",false},{"error",QStringLiteral("请输入有效的正多边形边数")}};
        if ((item->sides!=next.sides || item->geometryEdited) && selectedPart().id==id) {
            m_partObjectId.clear();
            m_selectedEdge=m_selectedNode=-1;
        }
    }
    if (!next.clip.isEmpty() && fields.value("sceneDimensions").toBool() &&
        (fields.contains("w") || fields.contains("h"))) {
        // Scale the visible fragment and its mask together about the same corner.
        const auto box=next.fragmentDimensions();
        const auto w=fields.value("w",box.width()).toDouble();
        const auto h=fields.value("h",box.height()).toDouble();
        if (box.isEmpty() || !qIsFinite(w) || !qIsFinite(h) || w<=0 || h<=0)
            return {{"ok",false},{"error",QStringLiteral("尺寸必须大于零")}};
        QTransform scale;
        scale.translate(box.left(),box.top());
        scale.scale(w/box.width(),h/box.height());
        scale.translate(-box.left(),-box.top());
        next.transformInScene(scale);
        fields.remove("w");
        fields.remove("h");
    } else if ((fields.contains("w") || fields.contains("h")) && next.w>0 && next.h>0) {
        const double scaleX=std::hypot(next.linear.m11(),next.linear.m12());
        const double scaleY=std::hypot(next.linear.m21(),next.linear.m22());
        if (fields.value("sceneDimensions").toBool()) {
            if (fields.contains("w")) fields["w"]=fields.value("w").toDouble()/scaleX;
            if (fields.contains("h")) fields["h"]=fields.value("h").toDouble()/scaleY;
        }
        if (next.preservesProportions() || fields.value("lockRatio").toBool()) {
            const double ratio=fields.contains("w") ? fields.value("w").toDouble()/next.w
                                                   : fields.value("h").toDouble()/next.h;
            if (!qIsFinite(ratio) || ratio<=0) return {{"ok",false},{"error",QStringLiteral("尺寸必须大于零")}};
            fields["w"]=next.w*ratio;
            fields["h"]=next.h*ratio;
        }
    }
    if (!applyFields(next,fields)) return invalid("文字样式或图形不透明度无效");
    if (fields.contains("rotation")) next.setRotationDegrees(rotation);
    if (fields.contains("lineParameters")) {
        QLineF line;
        const auto values=fields.value("lineParameters").toMap();
        if (values.isEmpty() || !editableLine(next,line))
            return invalid("请选择独立直线或箭头");
        for (auto it=values.cbegin();it!=values.cend();++it) {
            bool ok=false;
            const auto value=it.value().toDouble(&ok);
            if (!ok || !qIsFinite(value)) return invalid("请输入有效的直线参数");
            if (it.key()=="startX") line.setP1({value,line.y1()});
            else if (it.key()=="startY") line.setP1({line.x1(),value});
            else if (it.key()=="endX") line.setP2({value,line.y2()});
            else if (it.key()=="endY") line.setP2({line.x2(),value});
            else if (it.key()!="length" && it.key()!="angle") return invalid("未知直线参数");
        }
        if (line.isNull() || !qIsFinite(line.length())) return invalid("直线端点不能重合");
        if (values.contains("length")) {
            const auto length=values["length"].toDouble();
            if (length<=0) return invalid("长度必须大于零");
            line.setLength(length);
        }
        if (values.contains("angle")) line.setAngle(std::remainder(values["angle"].toDouble(),360.));
        const auto local=next.localToScene().inverted().map(line);
        if (local.isNull() || !qIsFinite(local.length())) return invalid("直线长度无效");
        const auto &edge=next.edges.first();
        next.nodes[edge.from]=local.p1();
        next.nodes[edge.to]=local.p2();
        next.geometryEdited=true;
    }
    const auto parent=next.group;
    next.group=item->group;
    *item=next;
    if (parent!=next.group) m_project.m_document.setItemGroup(id,parent);
    return QVariantMap{{QStringLiteral("ok"), true}};
}

QVariantMap Backend::itemsCommand(const QVariantMap &request)
{
    const auto op=request.value("op").toString();
    if (op == QLatin1String("add")) {
        const QVariantMap result = applyAdd(request);
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        const QString id = result.value(QStringLiteral("id")).toString();
        publishAddition(id);
        QVariantMap reply{{"ok",true}};
        reply[QStringLiteral("id")] = id;
        if (const Item *item = m_project.m_document.find(id))
            reply[QStringLiteral("item")] = item->toJson(true).toVariantMap();
        return reply;
    }
    if (op == QLatin1String("update")) {
        const QVariantMap result = applyUpdate(request);
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        return finishOk(QStringLiteral("已修改"));
    }
    if (op == QLatin1String("remove")) {
        for (const QString &id : request.value(QStringLiteral("ids")).toStringList())
            m_project.m_document.remove(id);
        if (request.contains(QStringLiteral("id")))
            m_project.m_document.remove(request.value(QStringLiteral("id")).toString());
        return finishOk(QStringLiteral("已删除"));
    }
    return {{"ok",false},{"error","未知操作"}};
}
QVariantMap Backend::historyCommand(const QVariantMap &request)
{
    const auto op=request.value("op").toString();
    if (op == QLatin1String("undo")) {
        if (m_project.m_document.undo()) {
            emit changed();
            return QVariantMap{{QStringLiteral("ok"), true}};
        }
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有可撤销的操作")}};
    }
    if (op == QLatin1String("redo")) {
        if (m_project.m_document.redo()) {
            emit changed();
            return QVariantMap{{QStringLiteral("ok"), true}};
        }
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有可重做的操作")}};
    }
    return {{"ok",false},{"error","未知操作"}};
}
}
