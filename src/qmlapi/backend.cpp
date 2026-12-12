#include <QSaveFile>
#include <QBuffer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include "qmlapi/backend.h"

#include <QDateTime>
#include <QDir>
#include <QRegularExpression>
#include <QFile>
#include <utility>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPdfWriter>
#include <QPageSize>
#include <QSvgGenerator>
#include <QtMath>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLineF>
#include <QStandardPaths>
#include <QPainterPath>
#include <QPolygonF>

#include "geometry/session_symbols.h"
#include "geometry/textbook.h"

namespace trace {

namespace {

bool applyStrokeFields(QJsonObject &style,const QVariantMap &fields)
{
    for (auto it=fields.begin();it!=fields.end();++it) {
        const auto &key=it.key();
        if (key=="stroke") {
            const QColor color(it.value().toString());
            if (!color.isValid()) return false;
            style[key]=color.name(QColor::HexArgb);
        } else if (key=="width" || key=="opacity" || key=="startLength" || key=="endLength" || key=="startWidth" || key=="endWidth") {
            bool ok=false;
            const double v=it.value().toDouble(&ok);
            if (!ok || !qIsFinite(v) || v<0 || v>(key=="opacity"?1:256)) return false;
            style[key]=v;
        } else {
            static const QMap<QString,QStringList> choices{
                {"pattern",{"none","solid","dash","dense","loose","dot","dashdot","dashdotdot","double"}},
                {"cap",{"butt","round","square"}},
                {"start",{"none","stealth","latex","triangle","triangleOpen","hook","bar","diamond","diamondOpen","square","squareOpen","circle","circleOpen"}}};
            const auto value=it.value().toString();
            if (!choices.value(key=="end"?"start":key).contains(value)) return false;
            style[key]=value;
        }
    }
    return !fields.isEmpty();
}

void applyFields(Item &item, const QVariantMap &request)
{
    if (!item.edges.isEmpty() || !item.clip.isEmpty()) {
        const double w=request.value("w",item.w).toDouble();
        const double h=request.value("h",item.h).toDouble();
        const double size=request.value("size",item.size).toDouble();
        const double sx=(item.w>0?w/item.w:1)*(item.kind==Kind::Symbol && item.size>0?size/item.size:1);
        const double sy=(item.h>0?h/item.h:1)*(item.kind==Kind::Symbol && item.size>0?size/item.size:1);
        if (qIsFinite(sx) && qIsFinite(sy) && sx>0 && sy>0 && (sx!=1 || sy!=1)) {
            const auto map=QTransform::fromScale(sx,sy);
            for (auto &p:item.clip) p=map.map(p);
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
    if (request.contains(QStringLiteral("spacing")))
        item.spacing = request.value(QStringLiteral("spacing")).toDouble();
    if (request.contains(QStringLiteral("stroke")))
        item.stroke = QColor(request.value(QStringLiteral("stroke")).toString());
    if (request.contains(QStringLiteral("fill"))) {
        const QString fill = request.value(QStringLiteral("fill")).toString();
        item.fill = (fill.isEmpty() || fill == QLatin1String("none")) ? QColor(Qt::transparent) : QColor(fill);
    }
    if (request.contains(QStringLiteral("width")))
        item.width = qBound(0.0, request.value(QStringLiteral("width")).toDouble(), 40.0);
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
}

QString prettyColor(const QColor &color)
{
    return color.alpha() == 0 ? QStringLiteral("无") : color.name(QColor::HexRgb).toUpper();
}

} // namespace

Backend::Backend(QObject *parent)
    : QObject(parent)
{
    m_document.resetHistory();
    m_saved = projectJson(false);
    m_draftTimer = new QTimer(this);
    m_draftTimer->setSingleShot(true);
    m_draftTimer->setInterval(600);
    connect(m_draftTimer, &QTimer::timeout, this, [this] { if (!flushDraft()) setHint(QStringLiteral("草稿保存失败，请另存工程")); });
    connect(this, &Backend::changed, this, &Backend::scheduleDraftSave);
}

QString Backend::draftPath() const
{
    const QString override = qEnvironmentVariable("SCISKETCH_DATA_DIR");
    const QString dir = override.isEmpty()
                            ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                            : override;
    QDir().mkpath(dir);
    return dir + QStringLiteral("/draft.trace");
}

QUrl Backend::draftUrl() const
{
    return QUrl::fromLocalFile(draftPath());
}

void Backend::scheduleDraftSave()
{
    if (m_draftTimer && m_adjustmentBoard<0)
        m_draftTimer->start();
}

bool Backend::openFile(const QUrl &url)
{
    return command({{"op","open"},{"path",url.toLocalFile()}}).value("ok").toBool();
}

bool Backend::saveFile(const QUrl &url)
{
    return command({{"op","save"},{"path",url.toLocalFile()}}).value("ok").toBool();
}

QVariantMap Backend::projectFileInfo(const QUrl &url) const
{
    if (!url.isLocalFile() || url.toLocalFile().isEmpty())
        return {};
    const QFileInfo info(url.toLocalFile());
    return {{"url", QUrl::fromLocalFile(info.absoluteFilePath())},
            {"name", info.completeBaseName()},
            {"folder", QDir::toNativeSeparators(info.absolutePath())},
            {"folderUrl", QUrl::fromLocalFile(info.absolutePath())},
            {"exists", info.isFile()}};
}

QVariantMap Backend::exportDestination(const QUrl &folder, const QString &naming,
                                       const QString &suffix) const
{
    QString directory = folder.toLocalFile();
    if (!QFileInfo(directory).isDir())
        directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (!QFileInfo(directory).isDir())
        directory = QDir::homePath();

    QString baseName;
    if (naming == "project-board") {
        baseName = m_documentName;
        static const QRegularExpression forbidden(QStringLiteral(R"([<>:"/\\|?*\x00-\x1F])"));
        baseName.replace(forbidden, QStringLiteral("-"));
        baseName = baseName.trimmed().left(120);
        baseName += QStringLiteral("-画板%1").arg(activeBoard()+1);
    } else {
        const auto pattern = naming == "compact-time" ? QStringLiteral("yyyyMMdd_HHmmss")
                                                      : QStringLiteral("yyyy-MM-dd_HH-mm-ss");
        baseName = QDateTime::currentDateTime().toString(pattern);
    }
    const QString extension = QStringList{"svg","pdf","png","jpg"}.contains(suffix) ? suffix : "svg";
    const QString fileName = baseName + '.' + extension;
    return {{"folder",QUrl::fromLocalFile(directory)},{"file",QUrl::fromLocalFile(QDir(directory).filePath(fileName))},
            {"name",fileName},{"folderPath",QDir::toNativeSeparators(directory)}};
}

bool Backend::exportFile(const QUrl &url, const QString &scope, int dpi, bool transparent, const QRectF &crop)
{
    return exportTo(url.toLocalFile(), scope, dpi, transparent, crop);
}

void Backend::newDocument()
{
    command(QVariantMap{{QStringLiteral("op"), QStringLiteral("new")}});
}

bool Backend::deleteProject(const QUrl &expectedFile)
{
    if (m_file != expectedFile) {
        setHint(QStringLiteral("当前工程已切换，请重新确认"));
        return false;
    }
    if (!m_file.isEmpty()) {
        const QString path = m_file.toLocalFile();
        if (!QFileInfo(path).isFile() || !QFile::moveToTrash(path)) {
            setHint(QStringLiteral("无法将工程文件移入回收站"));
            return false;
        }
    }

    newDocument();
    setHint(flushDraft() ? QStringLiteral("已删除工程")
                        : QStringLiteral("已删除工程，但未能更新本地草稿"));
    return true;
}

bool Backend::restoreDraft()
{
    if (!QFileInfo::exists(draftPath()))
        return false;
    return openFrom(draftPath());
}

QStringList Backend::examples() const
{
    const QString deployed = QCoreApplication::applicationDirPath() + QStringLiteral("/examples");
    const QString source = QStringLiteral(TRACE_SOURCE_DIR) + QStringLiteral("/examples");
    const QString dir = QFileInfo::exists(deployed) ? deployed : source;
    QStringList names;
    for (const QFileInfo &info : QDir(dir).entryInfoList({QStringLiteral("*.trace")}, QDir::Files, QDir::Name))
        names.append(info.completeBaseName());
    return names;
}

bool Backend::openExample(const QString &name)
{
    const QString deployed = QCoreApplication::applicationDirPath() + QStringLiteral("/examples/");
    const QString source = QStringLiteral(TRACE_SOURCE_DIR) + QStringLiteral("/examples/");
    for (const QString &prefix : {deployed, source}) {
        const QString path = prefix + name + QStringLiteral(".trace");
        if (!QFileInfo::exists(path))
            continue;
        if (!openFrom(path))
            return false;
        m_saved = projectJson(false);
        m_file.clear();
        if (m_customName.isEmpty()) m_documentName = name;
        emit documentMetaChanged();
        finishOk(QStringLiteral("已打开示例"));
        return true;
    }
    return false;
}

void Backend::setHint(const QString &hint)
{
    if (m_hint == hint)
        return;
    m_hint = hint;
    emit hintChanged();
}

bool Backend::selectionHasGroup() const
{
    for (const Item &item : m_document.items) {
        if (item.selected && !item.group.isEmpty())
            return true;
    }
    return false;
}

QString Backend::selectionLabel() const
{
    const int count = m_document.selection.size();
    if (count == 0)
        return QStringLiteral("未选择对象");
    if (count > 1)
        return QStringLiteral("%1 个图形").arg(count);
    for (const Item &item : m_document.items)
        if (item.selected)
            return item.label();
    return QStringLiteral("未选择对象");
}

QString Backend::selectionSize() const
{
    if (m_document.selection.isEmpty())
        return QString();
    const QRectF box = m_document.selectionBounds();
    return QStringLiteral("%1 × %2 px").arg(qRound(box.width())).arg(qRound(box.height()));
}

QString Backend::selectionStroke() const
{
    for (const Item &item : m_document.items)
        if (item.selected)
            return prettyColor(item.stroke);
    return QString();
}

QString Backend::selectionFill() const
{
    for (const Item &item : m_document.items)
        if (item.selected)
            return prettyColor(item.fill);
    return QString();
}

QVariantMap Backend::finishOk(const QString &hint)
{
    if (!hint.isEmpty())
        setHint(hint);
    m_document.refreshZ();
    m_document.pushState();
    emit changed();
    return QVariantMap{{QStringLiteral("ok"), true}};
}

void Backend::rotateSelection(double degrees)
{
    if (!qIsFinite(degrees) || m_document.selection.isEmpty()) return;
    degrees=std::remainder(degrees,360.);
    if (qFuzzyIsNull(degrees)) return;

    const auto center=m_document.selection.size()==1
        ? m_document.find(*m_document.selection.cbegin())->geometryCenter()
        : m_document.selectionBounds().center();
    QTransform rotation;
    rotation.translate(center.x(),center.y());
    rotation.rotate(-degrees);
    rotation.translate(-center.x(),-center.y());
    for (auto &item:m_document.items)
        if (item.selected) item.transformInScene(rotation);
    finishOk({});
}

namespace {
QPointF cubicTangent(const QPolygonF &anchors, const QPolygonF &handles, int index)
{
    const QPointF manual = handles.value(index);
    if (!manual.isNull())
        return manual;

    if (anchors.size() == 2 && handles.value(0).isNull() && handles.value(1).isNull()) {
        const QPointF chord = anchors.last() - anchors.first();
        const QPointF normal(chord.y(), -chord.x());
        return chord / 3 + normal * (index == 0 ? 0.18 : -0.18);
    }

    const int first = qMax(0, index - 1);
    const int last = qMin(int(anchors.size()) - 1, index + 1);
    return (anchors.at(last) - anchors.at(first)) / 6;
}
}

std::optional<Item> Backend::curveItem(const QString &tool,const QPolygonF &points,const QPolygonF &handles)
{
    if (points.isEmpty())
        return std::nullopt;
    Item item;
    item.kind = Kind::Curve;
    item.width = 0.8 * 4 / 3;
    item.pos = points.first();
    item.nodes.append(QPointF());
    if (tool == "curve" || tool == "arc") {
        for (int i=2; i<points.size(); i+=2) {
            const int from = item.nodes.size()-1;
            const QPointF through = points.at(i-1)-item.pos, end = points.at(i)-item.pos;
            if (tool == "arc" && Item::circularArc(item.nodes.last(),through,end).isEmpty())
                break;
            item.nodes.append(end);
            item.edges.append({from,from+1,true,through,{}, {},
                               tool == "arc" ? CurveForm::Arc : CurveForm::Quadratic});
        }
    } else {
        for (int i=1; i<points.size(); ++i) {
            const QPointF start = points.at(i-1)-item.pos, end = points.at(i)-item.pos;
            item.nodes.append(end);
            if (tool == "spline") {
                item.edges.append({i-1,i,true,{},{},{},CurveForm::Spline});
                continue;
            }
            const QPointF outgoing = cubicTangent(points,handles,i-1);
            const QPointF incoming = cubicTangent(points,handles,i);
            item.edges.append({i-1,i,true,start+outgoing,end-incoming,{},CurveForm::Cubic});
            if (i > 1 && !outgoing.isNull())
                item.nodeModes[QString::number(i-1)] = "smooth";
        }
    }
    if (item.edges.isEmpty())
        return std::nullopt;
    Backend::applyDefaultStyle(item);
    return item;
}

namespace {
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

QVariantMap Backend::applyAdd(const QVariantMap &request, bool takeSnapshot)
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
    if (!item.id.isEmpty() && m_document.hasLayer(item.id))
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
        const auto result=curveItem(form=="quadratic"?"curve":form,points,handles);
        if (!result || result->edges.size()!=(paired ? points.size()/2 : points.size()-1))
            return invalid("无法生成完整曲线，请检查圆弧是否共线");
        item.nodes=result->nodes;
        item.edges=result->edges;
        item.nodeModes=result->nodeModes;
        for (auto &node:item.nodes) node+=offset;
        for (auto &edge:item.edges) { edge.c1+=offset; edge.c2+=offset; }
    }
    applyDefaultStyle(item);
    auto fields=request;
    if (!item.edges.isEmpty()) fields.remove("points");
    applyFields(item,fields);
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
    Q_UNUSED(takeSnapshot)
    return {{"ok", true}, {"id", insertSelectedItem(std::move(item))}};
}

void Backend::applyDefaultStyle(Item &item)
{
    if (item.kind == Kind::Text || item.kind == Kind::Formula)
        item.stroke = QColor(QStringLiteral("#233454"));
    if (item.kind!=Kind::Symbol && item.kind!=Kind::Text && item.kind!=Kind::Formula)
        item.stroke=Qt::black;
    if (item.kind == Kind::Rect || item.kind == Kind::Ellipse)
        item.fill = QColor(QStringLiteral("#E8DEF9"));

}

QString Backend::insertSelectedItem(Item item)
{
    const QString id = m_document.add(std::move(item)).id;
    m_document.setSelection({id});
    return id;
}

void Backend::addDrawnItem(Item item)
{
    const QString id = insertSelectedItem(std::move(item));
    finishOk(QStringLiteral("已添加 %1").arg(id));
}

// Match the property panel's geometric dimensions. Selection bounds include
// constant screen/pen padding, which must not enter the resize ratio.
static QRectF fragmentDimensions(const Item &item)
{
    QPainterPath mask;
    mask.addPolygon(QPolygonF(item.clip));
    mask.closeSubpath();
    const auto map=item.localToScene();
    auto path=item.localPath();
    if (item.isLinework() || item.kind==Kind::Symbol) {
        QPainterPathStroker stroker;
        stroker.setWidth(qMax(0.001,item.width));
        path=stroker.createStroke(path);
    }
    const auto bounds=map.map(path.intersected(mask)).boundingRect();
    return bounds.isEmpty() ? map.map(QPolygonF(item.clip)).boundingRect() : bounds;
}

QVariantMap Backend::applyUpdate(const QVariantMap &request)
{
    const QString id = request.value(QStringLiteral("id")).toString();
    Item *item = m_document.find(id);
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
        const auto box=fragmentDimensions(next);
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
        if (next.preservesProportions()) {
            const double ratio=fields.contains("w") ? fields.value("w").toDouble()/next.w
                                                   : fields.value("h").toDouble()/next.h;
            if (!qIsFinite(ratio) || ratio<=0) return {{"ok",false},{"error",QStringLiteral("尺寸必须大于零")}};
            fields["w"]=next.w*ratio;
            fields["h"]=next.h*ratio;
        }
    }
    applyFields(next,fields);
    if (fields.contains("rotation")) next.setRotationDegrees(rotation);
    const auto parent=next.group;
    next.group=item->group;
    *item=next;
    if (parent!=next.group) m_document.setItemGroup(id,parent);
    return QVariantMap{{QStringLiteral("ok"), true}};
}

QVariantMap Backend::command(const QVariantMap &request)
{
    const auto op=request.value("op").toString();
    if (m_adjustmentBoard>=0 && op!="list" && op!="get" && op!="help" && op!="status")
        finishPropertyAdjustment(true);
    auto reply = execute(request);
    if (!reply.value("ok").toBool() && reply.contains("error"))
        setHint(reply.value("error").toString());
    return reply;
}

QVariantMap Backend::execute(const QVariantMap &request)
{
    const QString op = request.value(QStringLiteral("op")).toString();

    const auto action=request.value("action","list").toString();
    const auto target=request.value("id").toString();
    const auto fields=request.value("fields").toMap();
    if (op=="project") {
        if (action=="list") return {{"ok",true},{"examples",examples()},{"draft",draftPath()}};
        const auto name=request.value("name").toString();
        if (action=="example" && examples().contains(name) && openExample(name)) return execute({{"op","info"}});
        if (action=="fileInfo" && !request["path"].toString().isEmpty())
            return {{"ok",true},{"file",projectFileInfo(QUrl::fromLocalFile(request["path"].toString()))}};
        if (action=="destination") {
            const auto naming=request.value("naming","timestamp").toString();
            const auto format=request.value("format","svg").toString();
            if (!QStringList{"timestamp","compact-time","project-board"}.contains(naming) ||
                !QStringList{"svg","pdf","png","jpg"}.contains(format)) return invalid("导出命名或格式无效");
            return {{"ok",true},{"destination",exportDestination(QUrl::fromLocalFile(request["folder"].toString()),naming,format)}};
        }
        if (action=="draft" && flushDraft()) return {{"ok",true},{"path",draftPath()}};
        if (action=="delete" && request["confirm"].typeId()==QMetaType::Bool && request["confirm"].toBool() &&
            !m_file.isEmpty() && request["path"].toString()==m_file.toLocalFile() && deleteProject(m_file))
            return {{"ok",true}};
        return invalid("请检查工程操作、示例名或当前文件路径及删除确认");
    }
    if (op=="catalog") {
        const auto name=request["name"].toString();
        if (!name.isEmpty() && !masters().contains(name) && !isSessionSymbol(name) && !Item::mathShapes().contains(name))
            return invalid("元件不存在");
        QVariantMap reply{{"ok",true},{"subjects",componentCatalog()}};
        if (!name.isEmpty()) reply["preview"]=componentPreview(name);
        if (request.contains("query")) reply["matches"]=searchComponents(request["query"].toString());
        return reply;
    }
    if (op=="layers") {
        auto ids=request["ids"].toStringList();
        if (ids.isEmpty() && !target.isEmpty()) ids.append(target);
        for (const auto &id:ids) if (!m_document.hasLayer(id)) return invalid("未知图层："+id);
        bool ok=action=="list";
        if (action=="select" && !ids.isEmpty()) { selectLayers(ids); ok=true; }
        if (action=="rename" && !target.isEmpty()) ok=renameLayer(target,request["name"].toString());
        if (action=="move" && !target.isEmpty()) ok=moveLayer(target,request["target"].toString(),request["placement"].toString());
        if (action=="delete" && !ids.isEmpty()) ok=deleteLayers(ids);
        if (action=="flag" && request["value"].typeId()==QMetaType::Bool &&
            (!target.isEmpty() || (request["all"].typeId()==QMetaType::Bool && request["all"].toBool()))) {
            const auto flag=request["flag"].toString();
            if (!QStringList{"expanded","hidden","locked"}.contains(flag)) return invalid("未知图层标记");
            ok=setLayerFlag(target,flag,request["value"].toBool());
            if (!ok) {
                for (const auto &row:layerList()) {
                    const auto layer=row.toMap();
                    if (!target.isEmpty() && target!=layer["id"].toString()) continue;
                    if (flag=="expanded" && !layer["group"].toBool()) continue;
                    ok=layer[flag].toBool()==request["value"].toBool();
                    if (!ok) break;
                }
            }
        }
        if (!ok) return invalid("图层操作失败，请检查参数和层级");
        return {{"ok",true},{"layers",layerList()}};
    }
    if (op=="selection") return {{"ok",true},{"selection",selectionInfo()},{"ids",m_document.selection.values()}};
    if (op=="part") {
        if (action=="clear") {clearPartSelection();return {{"ok",true}};}
        if (!target.isEmpty()) {
            const bool node=request.contains("node");
            const auto n=request.value(node?"node":"edge",0);
            bool valid=false;
            const int index=n.toInt(&valid);
            if (!valid || index<0 || n.toDouble()!=index || (node && request.contains("edge")) ||
                !selectPart(target,node?-1:index,node?index:-1)) return invalid("无效的边或节点");
        }
        if (request.contains("fields") && !editPart(fields)) return invalid("边或节点参数无效");
        auto part=partInfo();
        QVariantList coords;
        for (const auto &v:part["nodes"].toList()) {
            const auto p=v.toPointF();
            coords.append(QVariant(QVariantList{p.x(),p.y()}));
        }
        if (!part.contains("id")) return invalid("没有选中的边或节点");
        part["nodes"]=coords;
        return {{"ok",true},{"part",part}};
    }
    if (op=="stroke" || op=="rotate" || op=="transform") {
        if (!hasSelection()) return invalid("请先选择图形");
        if (op=="stroke") {
            if (!editObjectStroke(fields)) return invalid("描边参数无效");
        } else if (op=="rotate") {
            bool valid=false;
            const auto degrees=request["degrees"].toDouble(&valid);
            if (!valid || !qIsFinite(degrees)) return invalid("旋转角度无效");
            rotateSelection(degrees);
        } else {
            const auto values=request["matrix"].toList();
            if (values.size()!=6) return invalid("matrix 需要六个数");
            double v[6];
            for (int i=0;i<6;++i) {
                bool valid=false;
                v[i]=values[i].toDouble(&valid);
                if (!valid || !qIsFinite(v[i])) return invalid("无效的仿射系数");
            }
            const QTransform map(v[0],v[1],v[2],v[3],v[4],v[5]);
            if (!map.isInvertible()) return invalid("变换矩阵不可逆");
            for (auto &item:m_document.items) if (item.selected) item.transformInScene(map);
            finishOk({});
        }
        return {{"ok",true},{"selection",selectionInfo()}};
    }

    if (op == QLatin1String("batch")) {
        const QJsonArray commands = QJsonDocument::fromVariant(request.value(QStringLiteral("commands"))).array();
        if (commands.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("缺少批量命令")}};
        const Document before = m_document;
        const PartSelection partBefore{m_partObjectId,m_selectedEdge,m_selectedNode};
        QVariantList results;
        int index = 0;
        for (const QJsonValue &value : commands) {
            const QVariantMap sub = value.toObject().toVariantMap();
            const QString action = sub.value("op").toString();
            const QStringList edits{"stroke","part","rotate","transform","layers","add","update","select","remove","group","ungroup","copy","flip","layer","align","cut","nudge"};
            const QVariantMap result = edits.contains(action) ? command(sub)
                : QVariantMap{{"ok",false},{"error",QStringLiteral("批处理只支持图形编辑")}};
            if (!result.value(QStringLiteral("ok")).toBool()) {
                m_document = before;
                m_partObjectId=partBefore.id;
                m_selectedEdge=partBefore.edge;
                m_selectedNode=partBefore.node;
                QVariantMap failure = result;
                failure[QStringLiteral("index")] = index;
                emit changed();
                return failure;
            }
            results.append(result);
            ++index;
        }
        const auto after = m_document.state();
        m_document = before;
        m_document.load(after);
        auto response=finishOk(QStringLiteral("已应用 %1 条编辑").arg(commands.size()));
        response["results"]=results;
        return response;
    }

    if (op == QLatin1String("add")) {
        const QVariantMap result = applyAdd(request, true);
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        const QString id = result.value(QStringLiteral("id")).toString();
        QVariantMap reply = finishOk(QStringLiteral("已添加 %1").arg(id));
        reply[QStringLiteral("id")] = id;
        if (const Item *item = m_document.find(id))
            reply[QStringLiteral("item")] = item->toJson(true).toVariantMap();
        return reply;
    }
    if (op == QLatin1String("select")) {
        m_partObjectId.clear();
        m_selectedEdge=m_selectedNode=-1;
        const QStringList ids = request.value(QStringLiteral("ids")).toStringList();
        if (request.value(QStringLiteral("clear")).toBool())
            m_document.clearSelection();
        if (!ids.isEmpty())
            m_document.setSelection(ids);
        else if (request.contains(QStringLiteral("id")))
            m_document.setSelection({request.value(QStringLiteral("id")).toString()});
        emit changed();
        return QVariantMap{{QStringLiteral("ok"), true}};
    }
    if (op == QLatin1String("update")) {
        const QVariantMap result = applyUpdate(request);
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        return finishOk(QStringLiteral("已修改"));
    }
    if (op == QLatin1String("remove")) {
        for (const QString &id : request.value(QStringLiteral("ids")).toStringList())
            m_document.remove(id);
        if (request.contains(QStringLiteral("id")))
            m_document.remove(request.value(QStringLiteral("id")).toString());
        return finishOk(QStringLiteral("已删除"));
    }
    if (op == QLatin1String("undo")) {
        if (m_document.undo()) {
            emit changed();
            return QVariantMap{{QStringLiteral("ok"), true}};
        }
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有可撤销的操作")}};
    }
    if (op == QLatin1String("redo")) {
        if (m_document.redo()) {
            emit changed();
            return QVariantMap{{QStringLiteral("ok"), true}};
        }
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有可重做的操作")}};
    }
    if (op == QLatin1String("layer")) {
        const QString mode = request.value(QStringLiteral("mode")).toString();
        QStringList ids = request.value(QStringLiteral("ids")).toStringList();
        if (mode == QLatin1String("front"))
            m_document.moveToTop(ids);
        else if (mode == QLatin1String("back"))
            m_document.moveToBottom(ids);
        else if (mode == QLatin1String("up"))
            m_document.raise(ids);
        else
            m_document.lower(ids);
        return finishOk(QStringLiteral("已调整叠放顺序"));
    }
    if (op == QLatin1String("align")) {
        const QString axis = request.value(QStringLiteral("axis"), QStringLiteral("left")).toString();
        const auto reference = selectedCount() > 1 ? m_document.selectionBounds() : QRectF{};
        for (Item &item : m_document.items) {
            if (!item.selected)
                continue;
            const QRectF bounds = item.selectionBounds();
            if (axis == "top")
                item.pos.ry() += reference.top() - bounds.top();
            else if (axis == "middle")
                item.pos.ry() += reference.center().y() - bounds.center().y();
            else if (axis == "bottom")
                item.pos.ry() += reference.bottom() - bounds.bottom();
            else if (axis == "right")
                item.pos.rx() += reference.right() - bounds.right();
            else if (axis == "center")
                item.pos.rx() += reference.center().x() - bounds.center().x();
            else
                item.pos.rx() += reference.left() - bounds.left();
        }
        return finishOk(QStringLiteral("已对齐"));
    }
    if (op == "nudge") {
        for (auto &item : m_document.items)
            if (item.selected) item.pos += QPointF(request.value("dx").toDouble(), request.value("dy").toDouble());
        return finishOk({});
    }
    if (op == "clipCopy" || op == "clipCut") {
        if (!hasSelection()) return {{"ok",false}};
        m_clipboard=Document{};
        m_clipboard.copySelectedFrom(m_document,{});
        if (op == "clipCut")
            for (const auto &id:m_document.selection.values()) m_document.remove(id);
        return finishOk(QStringLiteral("已放入 Trace 剪贴板"));
    }
    if (op == "copy" || op == "clipPaste") {
        const double dx = request.value(QStringLiteral("dx"), 16).toDouble();
        const double dy = request.value(QStringLiteral("dy"), 16).toDouble();
        const auto ids=m_document.copySelectedFrom(op=="copy"?m_document:m_clipboard,{dx,dy});
        if (ids.isEmpty())
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("没有选中对象")}};
        return finishOk(QStringLiteral("已复制 %1 个图形").arg(ids.size()));
    }
    if (op == QLatin1String("flip")) {
        const QRectF box = m_document.selectionBounds();
        const QTransform reflection(-1,0,0,1,2*box.center().x(),0);
        for (Item &item : m_document.items) {
            if (!item.selected)
                continue;
            item.transformInScene(reflection);
        }
        return finishOk(QStringLiteral("已水平翻转"));
    }
    if (op == QLatin1String("cut")) {
        for (const auto &key : {"x1","y1","x2","y2","gap"}) {
            if (QString::fromLatin1(key)=="gap" && !request.contains(key)) continue;
            const auto value=QJsonValue::fromVariant(request.value(key));
            if (!value.isDouble() || !qIsFinite(value.toDouble())) return invalid("切割坐标与间距必须是有效数字");
        }
        const QPointF a(request["x1"].toDouble(),request["y1"].toDouble());
        const QPointF b(request["x2"].toDouble(),request["y2"].toDouble());
        const double gap=request.value("gap",6.).toDouble();
        if (gap<0 || gap>1000) return invalid("切割间距须在 0–1000 px 之间");
        if (QLineF(a,b).length()<1e-6) return invalid("切割线太短");
        if (m_document.selection.isEmpty()) return invalid("请先选中要切割的图形");
        const auto pieces=m_document.cutPreview(a,b,gap);
        if (pieces.isEmpty()) return invalid("切割线未穿过可切割的图形");
        const auto ids=m_document.applyCut(pieces);
        m_partObjectId.clear();
        m_selectedEdge=m_selectedNode=-1;
        auto reply=finishOk(QStringLiteral("已切割 %1 个图形，生成 %2 部分").arg(pieces.size()).arg(ids.size()));
        reply["ids"]=ids;
        reply["gap"]=gap;
        return reply;
    }

    if (op == QLatin1String("list")) {
        QVariantList list;
        for (const Item &item : m_document.items)
            list.append(item.toJson(true).toVariantMap());
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("items"), list},
                           {"boardCount",boardCount()},{"activeBoard",activeBoard()}};
    }
    if (op=="renameProject") {
        const auto name=request.value("name").toString().trimmed();
        if (request.value("name").typeId()!=QMetaType::QString || name.isEmpty() || name.size()>160 ||
            name.contains('\n') || name.contains('\r') || name.contains(QChar::Null))
            return {{"ok",false},{"error","工程名须为 1 至 160 个字符的单行文字"}};
        m_documentName=m_customName=name;
        emit documentMetaChanged();
        emit changed();
        return {{"ok",true},{"name",name}};
    }
    if (op == QLatin1String("save")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        if (!saveTo(path))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("保存失败：%1").arg(path)}};
        m_saved = projectJson(false);
        m_file = QUrl::fromLocalFile(path);
        if (m_customName.isEmpty()) m_documentName = QFileInfo(path).completeBaseName();
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已保存"));
    }
    if (op == QLatin1String("open")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        if (!openFrom(path))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("打开失败：%1").arg(path)}};
        m_saved = projectJson(false);
        m_file = QUrl::fromLocalFile(path);
        if (m_customName.isEmpty()) m_documentName = QFileInfo(path).completeBaseName();
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已打开"));
    }
    if (op == QLatin1String("export")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        const QString scope = request.value(QStringLiteral("scope"), QStringLiteral("all")).toString();
        const int dpi = request.value(QStringLiteral("dpi"), 96).toInt();
        const auto coordinates = request.value("rect").toList();
        const QRectF crop = coordinates.size()==4 ? QRectF(coordinates[0].toDouble(),coordinates[1].toDouble(),
                                                          coordinates[2].toDouble(),coordinates[3].toDouble()) : QRectF{};
        if (!exportTo(path, scope, dpi, request.value("transparent").toBool(), crop))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("导出失败：%1").arg(path)}};
        return finishOk(QStringLiteral("已导出"));
    }
    if (op == QLatin1String("new")) {
        emit documentReplaced();
        m_document = Document();
        m_boards = {Document{}};
        m_activeBoard = 0;
        emit boardsChanged();
        m_file.clear();
        m_customName.clear();
        m_saved = projectJson(false);
        m_documentName = QStringLiteral("未命名工程");
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已新建"));
    }
    if (op == QLatin1String("group") || op == QLatin1String("ungroup")) {
        m_document.pushState();
        const QStringList ids = op == QLatin1String("group")
                                    ? m_document.groupSelected()
                                    : QStringList{m_document.ungroupSelected()};
        if (ids.isEmpty() || ids.first().isEmpty())
            return {{"ok",false},{"error",op=="group" ? QStringLiteral("请至少选择两个图层") : QStringLiteral("请选择一个组")}};
        QVariantMap reply = finishOk(op == QLatin1String("group")
                                         ? QStringLiteral("已编组 %1 个对象").arg(ids.size())
                                         : QStringLiteral("已取消编组"));
        reply[QStringLiteral("ids")] = ids;
        return reply;
    }
    if (op == "artboard") {
        const auto action = request.value("action","list").toString();
        if (action == "add") addBoard();
        else if (action == "switch" || action=="delete") {
            bool validIndex = false;
            const int index = request.value("index").toInt(&validIndex);
            if (!validIndex || index<0 || index>=boardCount() || request["index"].toDouble()!=index) return invalid("画板不存在");
            if (action=="delete") {
                if (request["confirm"]!=QVariant(true) || request["confirm"].typeId()!=QMetaType::Bool || !deleteBoard(index))
                    return invalid("删除画板需 confirm:true");
            } else if (!switchBoard(index)) return invalid("画板不存在");
        } else if (action != "list" || request.contains("rect")) {
            return {{"ok",false},{"error",QStringLiteral("使用 action=add 或 action=switch 管理独立画板")}};
        }
        return {{"ok",true},{"boardCount",boardCount()},{"activeBoard",activeBoard()}};
    }
    if (op == QLatin1String("help")) {
        QVariantMap categories;
        const QMap<QString, QStringList> groups = componentGroups();
        for (auto it = groups.begin(); it != groups.end(); ++it)
            categories.insert(it.key(), it.value());
        return QVariantMap{
            {QStringLiteral("ok"), true},
            {QStringLiteral("protocol"), 2},
            {QStringLiteral("application"), QStringLiteral("迹线 Trace")},
            {QStringLiteral("operations"), QStringLiteral(
                 "help list info get add update select remove batch undo redo layer align copy flip cut "
                 "group ungroup artboard save open export new clipCopy clipCut clipPaste nudge "
                 "renameProject project catalog layers selection part stroke rotate transform "
                 "view settings shortcuts tool ring snapshot ui")},
            {"version","0.3.0"},
            {"usage",QVariantMap{
                {"help","version, protocol, operations, usage, types, fields, categories. All indices zero-based."},
                {"info","active project, path, dirty flag, boards, undo and redo state"},
                {"list","items on active board"},{"get","id"},{"selection","selected ids and properties"},
                {"new","replaces active project, check info.dirty and save first"},
                {"open","path, replaces active project, check info.dirty first"},{"save","path to .trace file"},
                {"renameProject","name: nonempty single line, up to 160 UTF-16 units, preserves path"},
                {"project","action=list|example(name)|draft|fileInfo(path)|destination(folder,naming,format)|delete(path,confirm:true)"},
                {"export","path (.svg/.pdf/.png/.jpg), scope:content/selection/crop, rect:[x,y,w,h] for crop, dpi?, transparent?"},
                {"update","id and item fields to change"},{"select","id, ids or clear:true"},{"remove","id or ids"},
                {"undo","undo on active board"},{"redo","redo on active board"},
                {"layer","mode:front/back/up/down, ids?"},{"align","axis:left/center/right/top/middle/bottom"},
                {"copy","duplicate selection, dx?, dy?"},{"nudge","dx, dy"},{"flip","mirror selection horizontally"},
                {"cut","x1,y1,x2,y2 for infinite cutting line, gap:0..1000 scene px (default 6), returns ids"},{"rotate","degrees relative to current selection"},
                {"group","group selected layers"},{"ungroup","ungroup selection"},
                {"clipCopy","copy selection to Trace clipboard"},{"clipCut","cut selection to Trace clipboard"},
                {"clipPaste","paste from Trace clipboard, dx?, dy?"},
                {"artboard","action=list|add|switch(index)|delete(index,confirm:true)"},
                {"add","type, id?, x?, y?, w?, h?, points:[[x,y]], curve form + optional handles:[[dx,dy]], mathShapes by type + sides"},
                {"catalog","query? name? -> subjects, matches, preview"},
                {"layers","action=list|select(ids)|rename(id,name)|flag(id or all:true,flag:hidden/locked/expanded,value:bool)|move(id,target,placement:before/after/into/root)|delete(ids)"},
                {"part","id, edge or node (0-based), fields? {x,y} scene coordinates or {handle:1|2,x,y} or stroke fields, action=clear"},
                {"stroke","select first, fields:{width(px),stroke,opacity(0..1),pattern,cap,start,end,startLength,startWidth,endLength,endWidth}"},
                {"transform","select first, matrix:[m11,m12,m21,m22,dx,dy] or rotate {degrees}"},
                {"view","action=get|fit|center|actual|set, zoom(1..1600),panX,panY,fineTune,panel:style/layers/closed"},
                {"settings","read defaults and ranges, write fields:{...}"},
                {"shortcuts","action=get|set(id,key e.g. Ctrl+J)|reset"},
                {"tool","action=get|set(name,symbol?,sides?)|finish|cancel"},
                {"ring","action=get|open(name:main/library/object,subject?)|wheel(delta)|pick(index)|curve(index)|close"},
                {"snapshot","path: absolute .png, returns pixelRatio"},
                {"ui","action=inspect|click|double|hover|drag(x,y,x2,y2,button?,shift?,ctrl?,alt?)|key(key)|text(text), window logical px"},
                {"batch","commands:[{op:...}], atomic drawing edits, results or index"}
            }},
            {QStringLiteral("types"), QStringLiteral("path line pen curve rect ellipse arrow text formula symbol")},
            {QStringLiteral("fields"), QStringLiteral(
                 "id type x y w h points quad text size font italic spacing stroke fill width flip z group "
                 "symbol startId endId startAnchor endAnchor mode rotation sides form handles")},
            {"mathShapes",Item::mathShapes()},
            {"curveForms",QStringList{"quadratic","cubic","spline","arc"}},
            {QStringLiteral("categories"), categories},
            {QStringLiteral("common"), commonComponents()},
            {"artboard",QStringLiteral("action=list|add|switch|delete, index 为从 0 开始的画板序号")},
            {QStringLiteral("export"), QStringLiteral("scope=content|selection|crop, rect=[x,y,w,h], transparent, dpi, format by suffix")}};
    }
    if (op == QLatin1String("get")) {
        const QString id = request.value(QStringLiteral("id")).toString();
        const Item *item = m_document.find(id);
        if (!item)
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("未知对象 ID：%1").arg(id)}};
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("item"), item->toJson(true).toVariantMap()}};
    }
    if (op == QLatin1String("info")) {
        return QVariantMap{{QStringLiteral("ok"), true},
                           {"name",m_documentName},{"path",m_file.toLocalFile()},{"dirty",dirty()},
                           {"canUndo",canUndo()},{"canRedo",canRedo()},
                           {QStringLiteral("count"), itemCount()},
                           {"boardCount",boardCount()},{"activeBoard",activeBoard()}};
    }

    return QVariantMap{{QStringLiteral("ok"), false},
                       {QStringLiteral("error"), QStringLiteral("未知操作：%1").arg(op)}};
}

QVariantList Backend::layerList() const
{
    QVariantList list;
    for (const auto &row:m_document.layerRows())
        list.append(QVariantMap{{"id",row.id},{"parent",row.parent},{"label",row.label},
            {"kind",row.kind},{"depth",row.depth},{"group",row.group},{"expanded",row.expanded},
            {"selected",row.selected},{"hidden",row.hidden},{"locked",row.locked},
            {"effectivelyHidden",row.effectivelyHidden},{"effectivelyLocked",row.effectivelyLocked}});
    return list;
}

void Backend::selectLayers(const QStringList &ids)
{
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    m_document.selectLayers(ids);
    emit changed();
}

bool Backend::setLayerFlag(const QString &id,const QString &flag,bool value)
{
    m_document.pushState();
    if (!m_document.setLayerFlag(id,flag,value)) return false;
    finishOk({});
    return true;
}

bool Backend::renameLayer(const QString &id,const QString &name)
{
    m_document.pushState();
    if (!m_document.renameLayer(id,name.trimmed())) return false;
    finishOk({});
    return true;
}

bool Backend::moveLayer(const QString &id,const QString &target,const QString &placement)
{
    m_document.pushState();
    if (!m_document.moveLayer(id,target,placement)) return false;
    finishOk({});
    return true;
}

bool Backend::deleteLayers(const QStringList &ids)
{
    m_document.pushState();
    if (!m_document.removeLayers(ids)) return false;
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    finishOk(QStringLiteral("已删除所选图层"));
    return true;
}

namespace {
QVector<QPointF *> handlesAt(Item &object,int node)
{
    QVector<QPointF *> result;
    for (auto &edge : object.edges) if (edge.curved && edge.form == CurveForm::Cubic) {
        if (edge.from==node) result.append(&edge.c1);
        if (edge.to==node) result.append(&edge.c2);
    }
    return result;
}

void alignNodeHandles(Item &object,int node,QPointF *driver=nullptr)
{
    const auto mode=object.nodeModes.value(QString::number(node)).toString();
    if (mode!="smooth" && mode!="symmetric") return;
    const auto handles=handlesAt(object,node);
    if (handles.size()!=2) return;
    if (!driver) driver=handles.first();
    auto *other=handles.first()==driver?handles.last():handles.first();
    const auto center=object.nodes.at(node);
    const auto direction=*driver-center;
    const double length=QLineF(center,*driver).length();
    if (length<1e-8) return;
    const double target=mode=="symmetric"?length:QLineF(center,*other).length();
    *other=center-direction*(target/length);
}
}
bool Backend::selectPart(const QString &id, int edge, int node)
{
    const auto *item=m_document.find(id);
    if (!item || !m_document.isEditable(*item)) return false;
    auto geometry=*item;
    if (!geometry.ensureEdges()) return false;
    if (node>=0) {
        if (node>=geometry.nodes.size()) return false;
        edge=-1;
    } else if (edge<0 || edge>=geometry.edges.size()) return false;
    m_partObjectId=id;
    m_selectedEdge=edge;
    m_selectedNode=node;
    m_document.setSelection({id});
    emit changed();
    return true;
}

void Backend::clearPartSelection()
{
    if (m_partObjectId.isEmpty()) return;
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    emit changed();
}

Backend::PartSelection Backend::selectedPart() const
{
    if (m_document.selection.size()!=1) return {};
    const QString id=*m_document.selection.cbegin();
    const auto *item=m_document.find(id);
    if (!item || !item->selected) return {};
    if (id==m_partObjectId) return {id,m_selectedEdge,m_selectedNode};

    // A standalone line or curve is already a complete selectable edge.
    if (item->kind!=Kind::Path && item->kind!=Kind::Curve && item->kind!=Kind::Arrow) return {};
    if (!item->edges.isEmpty()) {
        if (item->edges.size()==1) return {id,0,-1};
    } else if (item->kind!=Kind::Path || item->points.size()<=2) {
        return {id,0,-1};
    }
    return {};
}

void Backend::pickPart(int edge,int node)
{
    const QString id=selectedPart().id;
    selectPart(id,edge,node);
}

QVariantMap Backend::partInfo() const
{
    const auto part=selectedPart();
    const auto *item=m_document.find(part.id);
    if (!item || !item->selected) return {};
    auto local=*item;
    if (!local.ensureEdges()) return {};
    QVariantMap out{{"id",local.id},{"label",local.label()},{"edge",part.edge},{"node",part.node}};
    QVariantList edges,nodes;
    for (const auto &edge : local.edges)
        edges.append(QVariantMap{{"from",edge.from},{"to",edge.to},{"curved",edge.curved}});
    for (const auto &node : local.nodes) nodes.append(local.localToScene().map(node));
    out["edges"]=edges;out["nodes"]=nodes;
    if (part.node>=0 && part.node<nodes.size()) {
        const auto point=nodes.at(part.node).toPointF();
        out["x"]=point.x();out["y"]=point.y();
        out["nodeMode"]=local.nodeModes.value(QString::number(part.node)).toString("corner");
        out["pairedHandles"]=handlesAt(local,part.node).size()==2;
    }
    if (part.edge>=0 && part.edge<local.edges.size()) {
        QJsonObject config{{"width",local.width},{"stroke",local.stroke.name(QColor::HexArgb)}};
        for (auto it=local.lineStyle.begin();it!=local.lineStyle.end();++it) config[it.key()]=it.value();
        const auto &style=local.edges.at(part.edge).style;
        for (auto it=style.begin();it!=style.end();++it) config[it.key()]=it.value();
        out["style"]=config.toVariantMap();
    }
    return out;
}

bool Backend::editPart(const QVariantMap &fields)
{
    return applyPart(fields,true);
}

bool Backend::editObjectStroke(const QVariantMap &fields)
{
    return applyObjectStroke(fields,true);
}

bool Backend::applyObjectStroke(const QVariantMap &fields,bool record)
{
    QJsonObject changes;
    if (!applyStrokeFields(changes,fields)) return false;
    bool edited=false;
    for (auto &item:m_document.items) {
        if (!item.selected) continue;
        if (item.kind==Kind::Text || item.kind==Kind::Formula) continue;
        const bool needsEdges=item.kind==Kind::Symbol || item.kind==Kind::Arrow ||
            changes.contains("start") || changes.contains("end") ||
            changes.contains("pattern") || changes.contains("cap") || changes.contains("opacity");
        if (needsEdges && !item.ensureEdges()) continue;
        for (auto it=changes.begin();it!=changes.end();++it) {
            const auto key=it.key();
            if (key=="width") item.width=it.value().toDouble();
            else if (key=="stroke") item.stroke=QColor(it.value().toString());
            else item.lineStyle[key]=it.value();
            for (auto &edge:item.edges) edge.style.remove(key);
        }
        edited=true;
    }
    if (edited && record) finishOk({});
    return edited;
}

bool Backend::beginPropertyAdjustment()
{
    if (m_adjustmentBoard>=0 || m_document.selection.isEmpty()) return false;
    m_document.pushState();
    for (const auto &item:m_document.items)
        if (item.selected) m_adjustmentOriginals.append(item);
    m_adjustmentPart={m_partObjectId,m_selectedEdge,m_selectedNode};
    m_adjustmentBoard=m_activeBoard;
    m_adjustmentChanged=false;
    if (m_draftTimer) m_draftTimer->stop();
    return true;
}

bool Backend::previewPropertyAdjustment(const QString &target,const QVariantMap &fields)
{
    if (m_adjustmentBoard!=m_activeBoard || fields.isEmpty() ||
        (target!="part" && target!="outline" && target!="object")) return false;
    if (m_document.selection.size()!=m_adjustmentOriginals.size()) {
        finishPropertyAdjustment(true);
        return false;
    }

    QVector<Item *> items;
    for (const auto &original:m_adjustmentOriginals) {
        auto *item=m_document.find(original.id);
        if (!item || !item->selected) { finishPropertyAdjustment(true); return false; }
        items.append(item);
    }
    QVector<Item> previous;
    for (qsizetype i=0;i<items.size();++i) {
        previous.append(*items.at(i));
        *items.at(i)=m_adjustmentOriginals.at(i);
    }
    const PartSelection previousPart{m_partObjectId,m_selectedEdge,m_selectedNode};
    m_partObjectId=m_adjustmentPart.id;
    m_selectedEdge=m_adjustmentPart.edge;
    m_selectedNode=m_adjustmentPart.node;
    bool ok=true;
    if (target=="part") ok=applyPart(fields,false);
    else if (target=="outline") ok=applyObjectStroke(fields,false);
    else {
        for (const auto &original:m_adjustmentOriginals) {
            auto request=fields;
            request["id"]=original.id;
            if (!applyUpdate(request).value("ok").toBool()) { ok=false; break; }
        }
    }
    if (!ok) {
        for (qsizetype i=0;i<items.size();++i) *items.at(i)=previous.at(i);
        m_partObjectId=previousPart.id;
        m_selectedEdge=previousPart.edge;
        m_selectedNode=previousPart.node;
        return false;
    }
    m_adjustmentChanged=true;
    emit changed();
    return true;
}

void Backend::finishPropertyAdjustment(bool commit)
{
    const bool sameBoard=m_adjustmentBoard==m_activeBoard;
    m_adjustmentBoard=-1;
    const auto originals=std::exchange(m_adjustmentOriginals,{});
    const bool changedDuringAdjustment=std::exchange(m_adjustmentChanged,false);
    if (!sameBoard) return;
    if (!changedDuringAdjustment) { scheduleDraftSave(); return; }
    if (commit) {
        finishOk({});
        return;
    }
    for (const auto &original:originals) {
        if (auto *item=m_document.find(original.id)) {
            *item=original;
            item->selected=m_document.selection.contains(original.id);
        }
    }
    m_partObjectId=m_adjustmentPart.id;
    m_selectedEdge=m_adjustmentPart.edge;
    m_selectedNode=m_adjustmentPart.node;
    emit changed();
}

bool Backend::previewPart(const QVariantMap &fields)
{
    return applyPart(fields,false);
}

void Backend::commitPartPreview()
{
    finishOk({});
}

bool Backend::applyPart(const QVariantMap &fields, bool record)
{
    const auto part=selectedPart();
    auto *item=m_document.find(part.id);
    if (!item || !item->selected || fields.isEmpty()) return false;
    auto next=*item;
    if (!next.ensureEdges()) return false;
    if (fields.contains("handle")) {
        const int edgeIndex = part.edge >= 0 ? part.edge : fields.value("handleEdge",-1).toInt();
        if (edgeIndex < 0 || edgeIndex >= next.edges.size()) return false;
        auto &segment = next.edges[edgeIndex];
        const int handle = fields.value("handle").toInt();
        const bool cubic = segment.form == CurveForm::Cubic;
        if (!segment.curved || segment.form == CurveForm::Spline || (handle != 1 && (handle != 2 || !cubic)))
            return false;
        const int anchor = handle == 1 ? segment.from : segment.to;
        if (part.node >= 0 && (!cubic || part.node != anchor)) return false;
        bool goodX = false, goodY = false;
        const double x = fields.value("x").toDouble(&goodX), y = fields.value("y").toDouble(&goodY);
        if (!goodX || !goodY || !qIsFinite(x) || !qIsFinite(y)) return false;
        auto &driver = handle == 1 ? segment.c1 : segment.c2;
        const auto newPoint=next.localToScene().inverted().map(QPointF(x,y));
        next.geometryEdited |= driver!=newPoint;
        driver = newPoint;
        if (cubic) alignNodeHandles(next,anchor,&driver);
        if (segment.form == CurveForm::Arc && next.edgePath(segment).isEmpty()) return false;
        *item = next;
        if (record) finishOk({});
        else emit partPreviewChanged();
        return true;
    }
    if (part.node>=0 && part.node<next.nodes.size()) {
        if (fields.contains("nodeMode")) {
            const auto value=fields.value("nodeMode").toString();
            if (value!="corner" && (handlesAt(next,part.node).size()!=2 ||
                (value!="smooth" && value!="symmetric"))) return false;
            next.nodeModes[QString::number(part.node)]=value;
            alignNodeHandles(next,part.node);
            *item=next;
            if (record) finishOk({});
            else emit partPreviewChanged();
            return true;
        }
        if (!fields.contains("x") && !fields.contains("y")) return false;
        auto point=next.localToScene().map(next.nodes.at(part.node));
        const double x=fields.value("x",point.x()).toDouble(), y=fields.value("y",point.y()).toDouble();
        if (!qIsFinite(x)||!qIsFinite(y)) return false;
        const auto newPoint=next.localToScene().inverted().map(QPointF(x,y));
        const auto delta=newPoint-next.nodes.at(part.node);
        next.geometryEdited |= !delta.isNull();
        next.nodes[part.node]=newPoint;
        for (auto &edge : next.edges) {
            if (edge.curved && edge.form == CurveForm::Cubic) {
                if (edge.from==part.node) edge.c1+=delta;
                if (edge.to==part.node) edge.c2+=delta;
            }
            if (edge.form == CurveForm::Arc && (edge.from==part.node || edge.to==part.node) &&
                next.edgePath(edge).isEmpty()) return false;
        }
    } else if (part.edge>=0 && part.edge<next.edges.size()) {
        auto &segment=next.edges[part.edge];
        if (!applyStrokeFields(segment.style,fields)) return false;
    } else return false;
    *item=next;
    if (record) finishOk({});
    else emit partPreviewChanged();
    return true;
}

QVariantMap Backend::selectionInfo() const
{
    for (const Item &item : m_document.items) {
        if (!item.selected)
            continue;
        QVariantMap info = item.toJson(true).toVariantMap();
        info["rotation"]=item.rotationDegrees();
        info["proportional"]=item.preservesProportions();
        if (!item.clip.isEmpty()) {
            const auto box=fragmentDimensions(item);
            info["w"]=box.width();
            info["h"]=box.height();
            info.remove("sides");
        } else if (item.w>0 && item.h>0) {
            info["w"]=item.w*std::hypot(item.linear.m11(),item.linear.m12());
            info["h"]=item.h*std::hypot(item.linear.m21(),item.linear.m22());
        }
        if (item.kind!=Kind::Text && item.kind!=Kind::Formula) {
            auto copy=item;
            if (copy.kind==Kind::Arrow) copy.ensureEdges();
            auto style=copy.lineStyle.toVariantMap();
            style["width"]=item.width;
            style["stroke"]=item.stroke.name(QColor::HexArgb);
            info["outlineStyle"]=style;
        }
        info[QStringLiteral("label")] = item.label();
        info[QStringLiteral("size")] = item.kind == Kind::Text || item.kind == Kind::Formula
                                           ? item.fontSize : item.size;
        info[QStringLiteral("strokeName")] = item.stroke.name(QColor::HexArgb);
        info[QStringLiteral("fillName")] = item.isFilled() ? item.fill.name(QColor::HexArgb)
                                                           : QStringLiteral("none");
        info[QStringLiteral("hasFill")] = item.isFilled();
        info[QStringLiteral("count")] = m_document.selection.size();
        return info;
    }
    return QVariantMap{{QStringLiteral("count"), 0}};
}

QVariantList Backend::searchComponents(const QString &query) const
{
    QVariantList result;
    const QMap<QString, QStringList> groups = componentGroups();
    const QString needle = query.trimmed();
    for (const auto &name:Item::mathShapes())
        if (needle.isEmpty() || name.contains(needle) || QStringLiteral("数学").contains(needle))
            result.append(QVariantMap{{"name",name},{"group","数学"}});
    for (const QString &name : sessionSymbolNames()) {
        if (needle.isEmpty() || name.contains(needle, Qt::CaseInsensitive)
            || QStringLiteral("常用").contains(needle))
            result.append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("group"), QStringLiteral("常用")}});
    }
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        for (const QString &name : it.value()) {
            if (!needle.isEmpty()
                && !name.contains(needle, Qt::CaseInsensitive)
                && !it.key().contains(needle, Qt::CaseInsensitive))
                continue;
            result.append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("group"), it.key()}});
        }
    }
    return result;
}

QStringList Backend::commonComponents() const
{
    // Protocol 2 legacy component suggestions. The live tool ring is queried via ring.
    return {QStringLiteral("三棱镜"), QStringLiteral("凸透镜"), QStringLiteral("平面镜"),
            QStringLiteral("单摆"), QStringLiteral("坐标轴"), QStringLiteral("正弦曲线"),
            QStringLiteral("苯环"), QStringLiteral("球棍模型")};
}

QStringList Backend::subjectOrder() const
{
    // 学科栏固定顺序（规范 §6 的四个学科在前，其余按数据分类补齐）
    const QStringList preferred{QStringLiteral("物理"), QStringLiteral("数学"), QStringLiteral("化学"),
                                QStringLiteral("平面几何"), QStringLiteral("立体几何"),
                                QStringLiteral("电路"), QStringLiteral("信号与电路"),
                                QStringLiteral("工程力学"), QStringLiteral("连接与箭头"),
                                QStringLiteral("流程与标注"), QStringLiteral("通用")};
    const QMap<QString, QStringList> groups = componentGroups();
    QStringList result;
    for (const QString &name : preferred)
        if (groups.contains(name))
            result.append(name);
    for (auto it = groups.begin(); it != groups.end(); ++it)
        if (!result.contains(it.key()))
            result.append(it.key());
    return result;
}

namespace {

QString number(double value)
{
    return QString::number(value, 'f', 2);
}

QString pathToString(const QPainterPath &path, const QPointF &offset, const QPointF &scale)
{
    QString d;
    const auto map = [&](const QPainterPath::Element &element) {
        return QPointF((element.x + offset.x()) * scale.x(), (element.y + offset.y()) * scale.y());
    };
    for (int i = 0; i < path.elementCount(); ++i) {
        const QPainterPath::Element element = path.elementAt(i);
        const QPointF point = map(element);
        switch (element.type) {
        case QPainterPath::MoveToElement:
            d += QStringLiteral("M%1 %2 ").arg(number(point.x()), number(point.y()));
            break;
        case QPainterPath::LineToElement:
            d += QStringLiteral("L%1 %2 ").arg(number(point.x()), number(point.y()));
            break;
        case QPainterPath::CurveToElement: {
            if (i + 2 >= path.elementCount())
                break;
            const QPointF c2 = map(path.elementAt(i + 1));
            const QPointF end = map(path.elementAt(i + 2));
            d += QStringLiteral("C%1 %2 %3 %4 %5 %6 ")
                     .arg(number(point.x()), number(point.y()), number(c2.x()), number(c2.y()),
                          number(end.x()), number(end.y()));
            i += 2;
            break;
        }
        default:
            break;
        }
    }
    return d;
}

} // namespace

QVariantMap Backend::componentPreview(const QString &name) const
{
    const auto shape=Item::mathShape(name);
    if (!shape.shape.isEmpty()) {
        const auto path=shape.localPath();
        const auto box=path.boundingRect();
        const double scale=60/qMax(box.width(),box.height());
        return {{"d",pathToString(path,-box.topLeft(),QPointF(scale,scale))},
                {"w",box.width()*scale},{"h",box.height()*scale}};
    }
    // 元件环里画的是元件实体轮廓，不是占位图标
    if (isSessionSymbol(name)) {
        const QJsonObject entry = sessionSymbols().value(name).toObject();
        QString d;
        for (const QJsonValue &value : entry.value(QStringLiteral("parts")).toArray()) {
            const QString part = value.toObject().value(QStringLiteral("d")).toString();
            if (!part.isEmpty())
                d += part + QLatin1Char(' ');
        }
        return QVariantMap{{QStringLiteral("d"), d},
                           {QStringLiteral("w"), entry.value(QStringLiteral("w")).toDouble(60)},
                           {QStringLiteral("h"), entry.value(QStringLiteral("h")).toDouble(55)}};
    }

    if (!masters().contains(name))
        return QVariantMap{};

    QPainterPath outline;
    QPainterPath ink;
    const QJsonArray parts = masters().value(name).toObject().value(QStringLiteral("parts")).toArray();
    readMasters(parts, 1.0, outline, ink);
    QPainterPath merged = outline;
    merged.addPath(ink);
    const QRectF box = merged.boundingRect();
    if (box.isEmpty() || box.width() <= 0 || box.height() <= 0)
        return QVariantMap{{QStringLiteral("d"), QString()},
                           {QStringLiteral("w"), 60}, {QStringLiteral("h"), 55}};

    // 归一化到原点，长边缩放到 60，保证所有母版在同一视觉尺度
    const double scale = 60.0 / qMax(box.width(), box.height());
    return QVariantMap{{QStringLiteral("d"), pathToString(merged, -box.topLeft(), QPointF(scale, scale))},
                       {QStringLiteral("w"), box.width() * scale},
                       {QStringLiteral("h"), box.height() * scale}};
}

QVariantMap Backend::componentCatalog() const
{
    QVariantMap catalog;
    const QMap<QString, QStringList> groups = componentGroups();
    for (auto it = groups.begin(); it != groups.end(); ++it)
        catalog.insert(it.key(), it.value());
    catalog.insert(QStringLiteral("数学"),Item::mathShapes());
    return catalog;
}

void Backend::undo()
{
    command(QVariantMap{{QStringLiteral("op"), QStringLiteral("undo")}});
}

void Backend::redo()
{
    command(QVariantMap{{QStringLiteral("op"), QStringLiteral("redo")}});
}

void Backend::addBoard()
{
    m_boards.append(Document{});
    switchBoard(m_boards.size()-1);
}

bool Backend::switchBoard(int index)
{
    if (index<0 || index>=m_boards.size()) return false;
    if (index==m_activeBoard) return true;
    finishPropertyAdjustment(false);
    emit documentReplaced();
    std::swap(m_document,m_boards[m_activeBoard]);
    std::swap(m_document,m_boards[index]);
    m_activeBoard=index;
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    emit boardsChanged();
    emit changed();
    return true;
}

bool Backend::deleteBoard(int index)
{
    if (index < 0 || index >= m_boards.size())
        return false;
    finishPropertyAdjustment(false);

    if (index == m_activeBoard) {
        emit documentReplaced();
        if (m_boards.size() == 1) {
            m_document = Document();
        } else {
            m_boards.removeAt(index);
            m_activeBoard = qMin(index, int(m_boards.size()) - 1);
            m_document = std::exchange(m_boards[m_activeBoard], Document());
        }
        m_partObjectId.clear();
        m_selectedEdge = m_selectedNode = -1;
    } else {
        m_boards.removeAt(index);
        if (index < m_activeBoard)
            --m_activeBoard;
    }
    emit boardsChanged();
    emit changed();
    setHint(QStringLiteral("已删除画板"));
    return true;
}

QJsonObject Backend::projectJson(bool includeActive) const
{
    QJsonArray boards;
    for (int index=0;index<m_boards.size();++index)
        boards.append((index==m_activeBoard?m_document:m_boards.at(index)).toJson(false));
    QJsonObject project{{"version",3},{"boards",boards}};
    if (!m_customName.isEmpty()) project["name"]=m_customName;
    if (includeActive) project["activeBoard"]=m_activeBoard;
    return project;
}

bool Backend::saveTo(const QString &path)
{
    const QJsonDocument document(projectJson());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const auto bytes = document.toJson(QJsonDocument::Indented);
    return file.write(bytes) == bytes.size() && file.commit();
}

bool Backend::openFrom(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return false;
    const auto obj = document.object();
    QJsonArray boards;
    int active = 0;
    if (obj.contains("boards")) {
        if (obj.value("version").toInt()!=3 || !obj.value("boards").isArray()) return false;
        boards = obj.value("boards").toArray();
        active = obj.value("activeBoard").toInt(0);
    } else {
        boards.append(obj);
    }
    if (boards.isEmpty() || active<0 || active>=boards.size()) return false;
    QVector<Document> loaded;
    loaded.reserve(boards.size());
    for (const auto &board : boards) {
        const auto data = board.toObject();
        if (!data.value("items").isArray()) return false;
        for (const auto &item : data.value("items").toArray()) if (!item.isObject()) return false;
        Document sheet;
        sheet.fromJson(data);
        sheet.clearSelection();
        sheet.resetHistory();
        loaded.append(std::move(sheet));
    }
    emit documentReplaced();
    m_customName=obj.value("name").toString().trimmed();
    m_documentName=m_customName.isEmpty() ? (path==draftPath() ? QStringLiteral("未命名工程") : QFileInfo(path).completeBaseName()) : m_customName;
    emit documentMetaChanged();
    m_boards = std::move(loaded);
    m_activeBoard = active;
    m_document = Document{};
    std::swap(m_document,m_boards[m_activeBoard]);
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    emit boardsChanged();
    emit changed();
    return true;
}

static bool exportCutSvg(const Document &doc,const QList<const Item *> &items,const QString &path,
                         QRectF bounds,const QString &title,bool transparent)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    QXmlStreamWriter out(&file);
    out.writeStartDocument();
    out.writeStartElement("svg");
    out.writeDefaultNamespace("http://www.w3.org/2000/svg");
    out.writeNamespace("http://www.w3.org/1999/xlink","xlink");
    const auto w=QString::number(bounds.width(),'g',15),h=QString::number(bounds.height(),'g',15);
    out.writeAttribute("width",w);
    out.writeAttribute("height",h);
    out.writeAttribute("viewBox","0 0 "+w+" "+h);
    out.writeTextElement("title",title);
    if (!transparent) {
        out.writeEmptyElement("rect");
        out.writeAttribute("width",w);
        out.writeAttribute("height",h);
        out.writeAttribute("fill","white");
    }
    for (qsizetype i=0;i<items.size();) {
        const auto &item=*items.at(i);
        const auto prefix=QStringLiteral("part%1-").arg(i);
        const bool clipped=!item.clip.isEmpty();
        if (clipped) {
            QStringList points;
            const auto map=item.localToScene();
            for (const auto &vertex:item.clip) {
                const auto p=map.map(vertex)-bounds.topLeft();
                points.append(QString::number(p.x(),'g',15)+","+QString::number(p.y(),'g',15));
            }
            out.writeStartElement("clipPath");
            out.writeAttribute("id",prefix+"mask");
            out.writeEmptyElement("polygon");
            out.writeAttribute("points",points.join(' '));
            out.writeEndElement();
            out.writeStartElement("g");
            out.writeAttribute("clip-path","url(#"+prefix+"mask)");
        }
        QByteArray data;
        QBuffer buffer(&data);
        if (!buffer.open(QIODevice::WriteOnly)) return false;
        QSvgGenerator generator;
        generator.setOutputDevice(&buffer);
        generator.setResolution(96);
        generator.setSize(bounds.size().toSize().expandedTo({1,1}));
        generator.setViewBox(QRectF(QPointF(),bounds.size()));
        QPainter painter;
        if (!painter.begin(&generator)) return false;
        painter.translate(-bounds.topLeft());
        do {
            doc.paintItem(&painter,*items.at(i++));
        } while (!clipped && i<items.size() && items.at(i)->clip.isEmpty());
        if (!painter.end()) return false;
        QXmlStreamReader xml(data);
        if (!xml.readNextStartElement() || xml.name()!=u"svg") return false;
        // Copy only the generated SVG contents. Scope paint-server IDs to this run.
        int depth=0;
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement()) {
                if (!depth && (xml.name()==u"title" || xml.name()==u"desc")) {
                    xml.skipCurrentElement();
                    continue;
                }
                ++depth;
                out.writeStartElement(xml.qualifiedName().toString());
                for (const auto &attr:xml.attributes()) {
                    auto value=attr.value().toString();
                    if (attr.name()==u"id") value.prepend(prefix);
                    else if (attr.name()==u"href" && value.startsWith('#')) value.insert(1,prefix);
                    else if (value.startsWith("url(#")) value.insert(5,prefix);
                    out.writeAttribute(attr.qualifiedName().toString(),value);
                }
            } else if (xml.isEndElement()) {
                if (!depth) break;
                --depth;
                out.writeEndElement();
            } else if (xml.isCharacters()) out.writeCharacters(xml.text().toString());
        }
        if (xml.hasError() || depth) return false;
        if (clipped) out.writeEndElement();
    }
    out.writeEndElement();
    out.writeEndDocument();
    return !out.hasError() && file.commit();
}

bool Backend::exportTo(const QString &path, const QString &scope, int dpi, bool transparentBackground,
                       const QRectF &crop)
{
    QRectF bounds;
    if (scope == "crop") bounds = crop.normalized();
    else if (scope == "selection") bounds = m_document.selectionBounds();
    else if (scope == "content" || scope == "all") {
        bounds = m_document.contentBounds();
        if (!bounds.isEmpty()) bounds = bounds.adjusted(-8,-8,8,8);
    } else return false;
    if (bounds.isEmpty() || !qIsFinite(bounds.left()) || !qIsFinite(bounds.top()) ||
        !qIsFinite(bounds.width()) || !qIsFinite(bounds.height()) ||
        bounds.width()>1000000 || bounds.height()>1000000) return false;

    const QFileInfo info(path);
    info.dir().mkpath(QStringLiteral("."));
    const QString suffix = info.suffix().toLower();

    if (!QStringList{"svg","pdf","png","jpg","jpeg"}.contains(suffix) || dpi < 1 || dpi > 9600)
        return false;
    if (transparentBackground && (suffix=="jpg" || suffix=="jpeg")) return false;
    QPainter painter;
    auto render = [&] {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipRect(bounds);
        for (const Item &item : m_document.items)
            if (m_document.isVisible(item) && (scope != "selection" || item.selected))
                m_document.paintItem(&painter,item);
    };
    if (suffix == QLatin1String("svg")) {
        // QSvgGenerator ignores painter clipping. Wrap clipped runs in native SVG
        // clip paths, preserving vector geometry, transparency and stacking order.
        QList<const Item *> visible;
        bool hasCuts=false;
        for (const auto &item:m_document.items) {
            if (!m_document.isVisible(item) || (scope=="selection" && !item.selected)) continue;
            visible.append(&item);
            hasCuts |= !item.clip.isEmpty();
        }
        if (hasCuts) return exportCutSvg(m_document,visible,path,bounds,m_documentName,transparentBackground);
        QSvgGenerator generator;
        generator.setFileName(path);
        generator.setSize(bounds.size().toSize());
        generator.setViewBox(QRect(QPoint(0, 0), bounds.size().toSize()));
        generator.setResolution(96);
        generator.setTitle(m_documentName);
        if (!painter.begin(&generator))
            return false;
        if (!transparentBackground) painter.fillRect(QRectF(QPointF(0, 0), bounds.size()), Qt::white);
        painter.translate(-bounds.topLeft());
        render();
        painter.end();
        return true;
    }

    if (suffix == QLatin1String("pdf")) {
        QPdfWriter writer(path);
        writer.setResolution(96);
        writer.setPageSize(QPageSize(bounds.size() * 72.0 / 96.0, QPageSize::Point));
        writer.setPageMargins(QMarginsF());
        if (!painter.begin(&writer))
            return false;
        if (!transparentBackground) painter.fillRect(QRectF(QPointF(0, 0), bounds.size()), Qt::white);

        painter.translate(-bounds.topLeft());
        render();
        painter.end();
        return true;
    }

    const double scale = dpi / 96.0;
    if (bounds.width()*scale > 32767 || bounds.height()*scale > 32767 ||
        bounds.width()*bounds.height()*scale*scale > 64000000) return false;
    QImage image(QSize(qCeil(bounds.width()*scale),qCeil(bounds.height()*scale)), QImage::Format_ARGB32_Premultiplied);
    image.setDotsPerMeterX(qRound(dpi / 0.0254));
    image.setDotsPerMeterY(qRound(dpi / 0.0254));
    image.fill(transparentBackground ? Qt::transparent : Qt::white);
    if (!painter.begin(&image))
        return false;
    painter.scale(scale, scale);
    painter.translate(-bounds.topLeft());
    render();
    painter.end();
    return image.save(path, suffix == "png" ? "PNG" : "JPG");
}

void Backend::seedDemo()
{
    m_documentName = QStringLiteral("棱镜色散研究");
    m_document = Document();

    if (openExample(QStringLiteral("00-棱镜色散研究"))) {
        m_documentName = QStringLiteral("棱镜色散研究");
        QVector<QString> prismIds;
        for (const auto &item : m_document.items)
            if (item.group == "prism") prismIds.append(item.id);
        m_document.setSelection(prismIds);
        return;
    }
    Item title;
    title.kind = Kind::Text;
    title.text = QStringLiteral("Dispersion of light");
    title.pos = QPointF(42, 60);
    title.fontKey = QStringLiteral("serif");
    title.fontSize = 54;
    title.stroke = QColor(QStringLiteral("#233454"));
    m_document.add(title);

    Item prism;
    prism.kind = Kind::Symbol;
    prism.symbol = QStringLiteral("三棱镜");
    prism.pos = QPointF(335, 150);
    prism.size = 4.5;
    prism.stroke = QColor(QStringLiteral("#344763"));
    prism.width = 1.7;
    prism.fill = QColor(QStringLiteral("#D6EBF4"));
    m_document.add(prism);

    for (int i = 0; i < 6; ++i) {
        Item beam;
        beam.kind = Kind::Arrow;
        beam.points = QPolygonF{QPointF(0, 0), QPointF(300, 27.0 + i * 22.0)};
        beam.pos = QPointF(502, 269);
        beam.stroke = QColor(QStringList{QStringLiteral("#8250CE"), QStringLiteral("#2696E3"),
                                        QStringLiteral("#23BE8A"), QStringLiteral("#F4CC22"),
                                        QStringLiteral("#FF8F25"), QStringLiteral("#F24454")}.at(i));
        beam.width = 6;
        m_document.add(beam);
    }
    m_document.clearSelection();
    m_document.resetHistory();
    setHint(QStringLiteral("已载入棱镜色散示例"));
    emit changed();
}

} // namespace trace
