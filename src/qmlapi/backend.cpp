#include "geometry/lineparameters.h"
#include "services/export.h"
#include "tools/selectiondrag.h"
#include <QScopedValueRollback>
#include "branding.h"
#include <QSaveFile>
#include "qmlapi/backend.h"
#include "core/pathjoin.h"
#include "interaction/batch.h"

#include <QDateTime>
#include <QDir>
#include <QRegularExpression>
#include <QFile>
#include <utility>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtMath>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLineF>
#include <QStandardPaths>
#include <QPainterPath>
#include <QPolygonF>

#include "geometry/session_symbols.h"
#include "geometry/boolean.h"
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
                {"join",{"miter","round","bevel"}},
                {"cap",{"butt","round","square"}},
                {"start",{"none","stealth","latex","triangle","triangleOpen","hook","bar","diamond","diamondOpen","square","squareOpen","circle","circleOpen"}}};
            const auto value=it.value().toString();
            if (!choices.value(key=="end"?"start":key).contains(value)) return false;
            // Only an explicit preset choice opts into fitted corners. Loading
            // old lines or changing unrelated fields never changes dash spacing.
            if (key=="pattern")
                style["fitDashCorners"]=value!="solid" && value!="none" && value!="double";
            style[key]=value;
        }
    }
    return !fields.isEmpty();
}

QString prettyColor(const QColor &color)
{
    return color.alpha() == 0 ? QStringLiteral("无") : color.name(QColor::HexRgb).toUpper();
}

} // namespace

Backend::Backend(QObject *parent)
    : QObject(parent)
{
    m_project.m_document.resetHistory();
    m_project.m_saved = projectJson(false);
    m_draftTimer = new QTimer(this);
    m_draftTimer->setSingleShot(true);
    m_draftTimer->setInterval(600);
    connect(m_draftTimer, &QTimer::timeout, this, [this] { if (!flushDraft()) setHint(QStringLiteral("草稿保存失败，请另存工程")); });
    connect(this,&Backend::changed,this,[this]{if (!previewing()) workspaceChanged();});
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
    if (m_draftTimer && !previewing())
        m_draftTimer->start();
}

bool Backend::openFile(const QUrl &url)
{
    return command({{"op","open"},{"path",url.toLocalFile()}}).value("ok").toBool();
}

bool Backend::needsMigration(const QUrl &url) const
{
    return !m_project.legacySourcePath.isEmpty() && url.isLocalFile() &&
           QFileInfo(url.toLocalFile())==QFileInfo(m_project.legacySourcePath);
}

bool Backend::saveFile(const QUrl &url, bool confirmMigration)
{
    return command({{"op","save"},{"path",url.toLocalFile()},{"confirmMigration",confirmMigration}}).value("ok").toBool();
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
        baseName = m_project.m_documentName;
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
    if (m_project.m_file != expectedFile) {
        setHint(QStringLiteral("当前工程已切换，请重新确认"));
        return false;
    }
    if (!m_project.m_file.isEmpty()) {
        const QString path = m_project.m_file.toLocalFile();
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
        m_project.m_saved = projectJson(false);
        m_project.m_file.clear();
        if (m_project.m_customName.isEmpty()) m_project.m_documentName = name;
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
    for (const Item &item : m_project.m_document.items) {
        if (item.selected && !item.group.isEmpty())
            return true;
    }
    return false;
}

QString Backend::selectionLabel() const
{
    const int count = m_project.m_document.selection.size();
    if (count == 0)
        return QStringLiteral("未选择对象");
    if (count > 1)
        return QStringLiteral("%1 个图形").arg(count);
    for (const Item &item : m_project.m_document.items)
        if (item.selected)
            return item.label();
    return QStringLiteral("未选择对象");
}

QString Backend::selectionSize() const
{
    if (m_project.m_document.selection.isEmpty())
        return QString();
    const QRectF box = m_project.m_document.selectionBounds();
    return QStringLiteral("%1 × %2 px").arg(qRound(box.width())).arg(qRound(box.height()));
}

QString Backend::selectionStroke() const
{
    for (const Item &item : m_project.m_document.items)
        if (item.selected)
            return prettyColor(item.stroke);
    return QString();
}

QString Backend::selectionFill() const
{
    for (const Item &item : m_project.m_document.items)
        if (item.selected)
            return prettyColor(item.fill);
    return QString();
}

QVariantMap Backend::finishOk(const QString &hint)
{
    if (!hint.isEmpty())
        setHint(hint);
    m_project.m_document.refreshZ();
    m_project.m_document.pushState();
    emit changed();
    return QVariantMap{{QStringLiteral("ok"), true}};
}

void Backend::rotateSelection(double degrees)
{
    if (!qIsFinite(degrees) || m_project.m_document.selection.isEmpty()) return;
    degrees=std::remainder(degrees,360.);
    if (qFuzzyIsNull(degrees)) return;

    const auto center=m_project.m_document.selection.size()==1
        ? m_project.m_document.find(*m_project.m_document.selection.cbegin())->geometryCenter()
        : m_project.m_document.selectionBounds().center();
    QTransform rotation;
    rotation.translate(center.x(),center.y());
    rotation.rotate(-degrees);
    rotation.translate(-center.x(),-center.y());
    for (auto &item:m_project.m_document.items)
        if (item.selected) item.transformInScene(rotation);
    finishOk({});
}

QVariantMap Backend::command(const QVariantMap &request)
{
    if (previewing() && !commands::readOnly(request))
        return {{"ok",false},{"code","USER_BUSY"},{"error","请先结束编辑"}};
    auto reply = execute(commands::normalize(request));
    if (!reply.value("ok").toBool() && reply.contains("error"))
        setHint(reply.value("error").toString());
    return reply;
}

QVariantMap Backend::execute(const QVariantMap &request)
{
    const auto op=request.value("op").toString();
    const auto spec=commands::lookup(op);
    if (spec.condition=="selection" && !hasSelection())
        return {{"ok",false},{"error","请先选择图形"}};
    if (spec.condition=="clipboard" && m_clipboard.items.isEmpty())
        return {{"ok",false},{"error","剪贴板为空"}};
    using commands::Domain;
    switch (spec.domain) {
    case Domain::Project: return projectCommand(request);
    case Domain::Layers: return layersCommand(request);
    case Domain::Selection: return selectionCommand(request);
    case Domain::Clipboard: return clipboardCommand(request);
    case Domain::Geometry: return geometryCommand(request);
    case Domain::Items: return itemsCommand(request);
    case Domain::History: return historyCommand(request);
    case Domain::Query: return queryCommand(request);
    case Domain::Batch: {
        EditBatch batch(*this,request.value("commands").toList());
        while (!batch.step()) {}
        return batch.commit(*this);
    }
    default: return {{"ok",false},{"error",QStringLiteral("未知操作：%1").arg(op)}};
    }
}

QVariantList Backend::layerList() const
{
    QVariantList list;
    for (const auto &row:m_project.m_document.layerRows())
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
    m_project.m_document.selectLayers(ids);
    emit changed();
}

bool Backend::setLayerFlag(const QString &id,const QString &flag,bool value)
{
    m_project.m_document.pushState();
    if (!m_project.m_document.setLayerFlag(id,flag,value)) return false;
    finishOk({});
    return true;
}

bool Backend::renameLayer(const QString &id,const QString &name)
{
    m_project.m_document.pushState();
    if (!m_project.m_document.renameLayer(id,name.trimmed())) return false;
    finishOk({});
    return true;
}

bool Backend::moveLayer(const QString &id,const QString &target,const QString &placement)
{
    m_project.m_document.pushState();
    if (!m_project.m_document.moveLayer(id,target,placement)) return false;
    finishOk({});
    return true;
}

bool Backend::deleteLayers(const QStringList &ids)
{
    m_project.m_document.pushState();
    if (!m_project.m_document.removeLayers(ids)) return false;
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
    const auto *item=m_project.m_document.find(id);
    if (!item || !m_project.m_document.isEditable(*item)) return false;
    auto geometry=*item;
    if (!geometry.ensureEdges()) return false;
    if (node>=0) {
        if (node>=geometry.nodes.size()) return false;
        edge=-1;
    } else if (edge<0 || edge>=geometry.edges.size()) return false;
    m_partObjectId=id;
    m_selectedEdge=edge;
    m_selectedNode=node;
    m_project.m_document.setSelection({id});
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
    if (m_project.m_document.selection.size()!=1) return {};
    const QString id=*m_project.m_document.selection.cbegin();
    const auto *item=m_project.m_document.find(id);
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

QVariantMap Backend::selectedPathAction() const
{
    const auto part=selectedPart();
    if (part.node<0 || previewing()) return {};
    return pathAction(m_project.m_document,part.id,part.node);
}

QVariantMap Backend::partInfo() const
{
    const auto part=selectedPart();
    const auto *item=m_project.m_document.find(part.id);
    if (!item || !item->selected) return {};
    auto local=*item;
    if (!local.ensureEdges()) return {};
    QVariantMap out{{"id",local.id},{"label",local.label()},{"edge",part.edge},{"node",part.node}};
    QVariantList edges,nodes;
    for (const auto &edge : local.edges)
        edges.append(QVariantMap{{"from",edge.from},{"to",edge.to},{"curved",edge.curved}});
    for (const auto &node : local.nodes) nodes.append(local.localToScene().map(node));
    out["edges"]=edges;out["nodes"]=nodes;
    const bool editable=local.isLinework() && local.clip.isEmpty() && !local.edges.isEmpty()
        && local.startId.isEmpty() && local.endId.isEmpty();
    out["editablePath"]=editable;
    out["closedContour"]=closedContour(local);
    out["canBreak"]=editable && part.node>=0 && (closedContour(local) ||
        (local.edges.first().from!=part.node && local.edges.last().to!=part.node));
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
    for (auto &item:m_project.m_document.items) {
        if (!item.selected) continue;
        if (item.kind==Kind::Text || item.kind==Kind::Formula) continue;
        const bool needsEdges=item.kind==Kind::Symbol || item.kind==Kind::Arrow ||
            changes.contains("start") || changes.contains("end") ||
            changes.contains("pattern") || changes.contains("cap") || changes.contains("opacity");
        if (needsEdges && !item.ensureEdges()) continue;
        for (auto it=changes.constBegin();it!=changes.constEnd();++it)
            item.setOutlineField(it.key(),it.value());
        edited=true;
    }
    if (edited && record) finishOk({});
    return edited;
}

bool Backend::beginPropertyAdjustment()
{
    if (m_adjustmentBoard>=0 || m_project.m_document.selection.isEmpty()) return false;
    m_project.m_document.pushState();
    for (const auto &item:m_project.m_document.items)
        if (item.selected) m_adjustmentOriginals.append(item);
    m_adjustmentPart={m_partObjectId,m_selectedEdge,m_selectedNode};
    beginPreview();
    m_adjustmentBoard=m_project.m_activeBoard;
    m_adjustmentChanged=false;

    return true;
}

bool Backend::previewPropertyAdjustment(const QString &target,const QVariantMap &fields)
{
    if (m_adjustmentBoard!=m_project.m_activeBoard || fields.isEmpty() ||
        (target!="part" && target!="outline" && target!="object")) return false;
    if (m_project.m_document.selection.size()!=m_adjustmentOriginals.size()) {
        finishPropertyAdjustment(true);
        return false;
    }

    QVector<Item *> items;
    for (const auto &original:m_adjustmentOriginals) {
        auto *item=m_project.m_document.find(original.id);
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
    else if (fields.contains("frame")) ok=m_project.m_document.applySelectionFrame(fields["frame"].toMap());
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
    const bool sameBoard=m_adjustmentBoard==m_project.m_activeBoard;
    m_adjustmentBoard=-1;
    m_adjustmentOriginals.clear();
    const bool changedDuringAdjustment=std::exchange(m_adjustmentChanged,false);
    if (!sameBoard) return;
    if (!commit) {
        m_partObjectId=m_adjustmentPart.id;
        m_selectedEdge=m_adjustmentPart.edge;
        m_selectedNode=m_adjustmentPart.node;
    }
    finishPreview(commit && changedDuringAdjustment);
}

void Backend::previewDrag(const SelectionDrag &drag,QPointF delta,bool centered,bool proportional)
{
    if (!previewing()) {
        beginPreview();
        if (drag.transforming()) m_project.m_document.pushDragState({});
    }
    drag.apply(m_project.m_document,delta,centered,proportional);
    QScopedValueRollback<bool> preview(m_dragPreview,true);
    emit changed();
}

void Backend::commitDrag(const QVector<Item> &originals)
{
    if (!previewing()) return;
    m_project.m_document.pushDragState(originals);
    m_previewBase.reset();
    emit changed();
}

void Backend::finishPreview(bool commit)
{
    if (!m_previewBase) return;
    if (commit) {
        m_previewBase.reset();
        finishOk({});
    } else {
        m_project.m_document=std::move(*m_previewBase);
        emit changed(); // visual rollback only
        m_previewBase.reset();
    }
}

bool Backend::previewPart(const QVariantMap &fields)
{
    const bool started=!previewing();
    beginPreview();
    if (applyPart(fields,false)) return true;
    if (started) m_previewBase.reset();
    return false;
}

void Backend::commitPartPreview()
{
    finishPreview(true);
}

bool Backend::applyPart(const QVariantMap &fields, bool record)
{
    const auto part=selectedPart();
    auto *item=m_project.m_document.find(part.id);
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
    const auto &document=m_project.m_document;
    if (document.hasLayerTargets()) {
        const auto rows=document.layerRows();
        QHash<QString,QString> locks;
        QSet<QString> scope;
        QStringList blocked;
        QString unlockId,unlockName;
        bool severalLocks=false;
        for (const auto &row:rows) {
            if (row.selected || scope.contains(row.parent)) scope.insert(row.id);
            const auto origin=row.locked ? row.id : locks.value(row.parent);
            if (!origin.isEmpty()) locks.insert(row.id,origin);
            if (!scope.contains(row.id) || origin.isEmpty()) continue;
            if (row.selected || row.locked) blocked.append(row.label);
            if (!unlockId.isEmpty() && unlockId!=origin) severalLocks=true;
            unlockId=origin;
        }
        if (!blocked.isEmpty()) {
            for (const auto &row:rows) if (row.id==unlockId) unlockName=row.label;
            return {{"count",document.selection.size()},{"readOnly",true},
                    {"lockedNames",blocked},{"lockOwner",severalLocks?QString():unlockId},
                    {"lockLabel",unlockName}};
        }
    }
    for (const Item &item : m_project.m_document.items) {
        if (!item.selected)
            continue;
        QVariantMap info = item.toJson(true).toVariantMap();
        bool canFill=true,canBoolean=selectedCount()>1,anyStroke=false,missingStroke=false;
        bool mixedFill=false, mixedFillOpacity=false, allFilled=true;
        bool allOutline=true, allText=true;
        QVariantMap firstStyle,mixedFields;
        static const QJsonObject defaults{{"opacity",1},{"pattern","solid"},{"cap","butt"},
            {"start","none"},{"end","none"},{"startLength",10},{"endLength",10},
            {"startWidth",7},{"endWidth",7}};
        for (const auto &selected:m_project.m_document.items) {
            if (!selected.selected) continue;
            auto shape=selected;
            const bool closed=shape.kind!=Kind::Text && shape.kind!=Kind::Formula &&
                shape.kind!=Kind::Symbol && shape.ensureEdges() && closedContour(shape);
            if (selectedCount()==1) {
                info["closedContour"]=closed;
                if (shape.isLinework() && !shape.edges.isEmpty())
                    info["pathNodeCount"]=shape.nodes.size();
            }
            canFill &= closed || selected.hasFill();
            canBoolean &= closed && booleanCandidate(document,selected);
            mixedFill |= selected.fill.rgb()!=item.fill.rgb() || selected.hasFill()!=item.hasFill();
            mixedFillOpacity |= selected.fill.alpha()!=item.fill.alpha();
            allFilled &= selected.hasFill();
            const bool text=selected.kind==Kind::Text || selected.kind==Kind::Formula;
            allOutline &= !text;
            allText &= text;
            auto inspect=[&](const QJsonObject &style){
                const double width=style.value("width").toDouble(selected.width);
                const auto pattern=style.value("pattern").toString(selected.lineStyle.value("pattern").toString());
                const auto color=QColor(style.value("stroke").toString(selected.stroke.name(QColor::HexArgb)));
                const bool painted=width>0 && pattern!="none";
                anyStroke |= painted;
                missingStroke |= !painted;
                QVariantMap current{{"width",width},{"stroke",color.name(QColor::HexArgb)}};
                for (auto it=defaults.constBegin();it!=defaults.constEnd();++it) {
                    auto v=style.value(it.key());
                    if (v.isUndefined()) v=shape.lineStyle.value(it.key());
                    current[it.key()]=(v.isUndefined()?it.value():v).toVariant();
                }
                current["join"]=style.value("join").toString(shape.lineStyle.value("join").toString(
                    current["cap"]=="round" ? "round" : "miter"));
                if (firstStyle.isEmpty()) firstStyle=current;
                else for (auto it=current.cbegin();it!=current.cend();++it)
                    if (it.value()!=firstStyle.value(it.key())) mixedFields[it.key()]=true;
            };
            if (shape.edges.isEmpty()) inspect({});
            else for (const auto &edge:shape.edges) inspect(edge.style);
        }
        if (selectedCount()==1) {
            auto copy=item;
            QLineF line;
            if (editableLine(copy,line))
                info["lineParameters"]=QVariantMap{{"startX",line.x1()},{"startY",line.y1()},
                    {"endX",line.x2()},{"endY",line.y2()},{"length",line.length()},
                    {"angle",std::remainder(line.angle(),360.)}};
        }
        info["hasStroke"]=anyStroke;
        info["partialStroke"]=anyStroke && missingStroke;
        info["canFill"]=canFill;
        info["canBoolean"]=canBoolean;
        info["canDivide"]=canBoolean && selectedCount()==2;
        info["canGroup"]=document.canGroupSelection();
        info["canUngroup"]=selectionHasGroup();
        const auto alignIssue=document.alignmentIssue(false);
        const auto distributeIssue=document.alignmentIssue(true);
        info["canAlign"]=alignIssue.isEmpty();
        info["canDistribute"]=distributeIssue.isEmpty();
        info["alignIssue"]=alignIssue;
        info["distributeIssue"]=distributeIssue;
        info["alignmentReference"]=alignLast() && alignIssue.isEmpty() && !document.alignmentAnchor().isEmpty() ? "last" : "selection";
        if (selectedCount()>1) {
            const auto &doc=m_project.m_document;
            const auto frame=doc.selectionGeometry();
            info["frame"]=QVariantMap{{"x",frame.x()},{"y",frame.y()},{"w",frame.width()},{"h",frame.height()}};
            info["anchorId"]=doc.alignmentAnchor();
            if (const auto *anchor=doc.find(doc.alignmentAnchor())) info["anchorLabel"]=anchor->label();
            bool mixedOpacity=false;
            for (const auto &other:doc.items) if (other.selected) {
                mixedOpacity |= other.objectOpacity!=item.objectOpacity;
            }
            info["mixedOpacity"]=mixedOpacity;
        }
        info["mixedStroke"]=!mixedFields.isEmpty();
        info["mixedFields"]=mixedFields;
        info["mixedFillOpacity"]=mixedFillOpacity;
        info["allFilled"]=allFilled;
        info["commonStroke"]=allOutline || allText;
        info["mixedFill"]=mixedFill;
        info["rotation"]=item.rotationDegrees();
        info["proportional"]=item.preservesProportions();
        if (!item.clip.isEmpty()) {
            const auto box=item.fragmentDimensions();
            info["w"]=box.width();
            info["h"]=box.height();
            info.remove("sides");
        } else if (item.w>0 && item.h>0) {
            info["w"]=item.w*std::hypot(item.linear.m11(),item.linear.m12());
            info["h"]=item.h*std::hypot(item.linear.m21(),item.linear.m22());
        }
        if (allOutline) {
            firstStyle["mixed"]=mixedFields;
            info["outlineStyle"]=firstStyle;
        }
        info[QStringLiteral("label")] = item.label();
        info[QStringLiteral("size")] = item.kind == Kind::Text || item.kind == Kind::Formula
                                           ? item.fontSize : item.size;
        info[QStringLiteral("strokeName")] = item.stroke.name(QColor::HexArgb);
        if (item.kind==Kind::Symbol && item.clip.isEmpty() && item.size>0) {
            const auto box=item.localPath().boundingRect();
            info["symbolWidth"]=box.width()*std::hypot(item.linear.m11(),item.linear.m12());
            info["symbolHeight"]=box.height()*std::hypot(item.linear.m21(),item.linear.m22());
        }
        info["canRound"]=item.canRound();
        info["fillOpacity"]=item.fill.alphaF();
        info[QStringLiteral("fillName")] = item.hasFill() ? item.fill.name(QColor::HexArgb)
                                                           : QStringLiteral("none");
        info[QStringLiteral("hasFill")] = item.hasFill();
        info[QStringLiteral("count")] = m_project.m_document.selection.size();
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

QStringList Backend::pendingPaths() const
{
    QStringList result;
    for (int i=0;i<boardCount();++i)
        if (pendingOnBoard(i)) result.append(m_project.m_sessions.value(boardKey(i)).description(i));
    return result;
}

bool Backend::resolvePaths(bool complete)
{
    QVector<QPair<int,Item>> ready;
    if (complete) {
        for (int i=0;i<boardCount();++i) {
            if (!pendingOnBoard(i)) continue;
            const auto path=m_project.m_sessions.value(boardKey(i));
            auto item=path.geometry();
            if (!item || ((path.tool=="curve" || path.tool=="arc") && path.anchors.size()%2==0)) {
                setHint(QStringLiteral("画板 %1 的路径尚未完整，请继续绘制").arg(i+1));
                return false;
            }
            ready.append({i,std::move(*item)});
        }
    }
    m_project.m_sessions.clear();
    emit pathsResolved();
    for (auto &[index,item]:ready) {
        auto &doc=index==m_project.m_activeBoard?m_project.m_document:m_project.m_boards[index];
        const auto id=doc.add(std::move(item)).id;
        doc.setSelection({id});
        doc.refreshZ();
        doc.pushState();
    }
    if (!ready.isEmpty()) emit changed();
    return true;
}

void Backend::addBoard()
{
    m_project.m_boards.append(Document{});
    switchBoard(m_project.m_boards.size()-1);
}

bool Backend::switchBoard(int index)
{
    if (index<0 || index>=m_project.m_boards.size()) return false;
    if (index==m_project.m_activeBoard) return true;
    finishPropertyAdjustment(false);
    emit documentReplaced();
    m_project.activate(index);
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    emit boardsChanged();
    emit changed();
    return true;
}

bool Backend::deleteBoard(int index)
{
    if (index < 0 || index >= m_project.m_boards.size())
        return false;
    finishPropertyAdjustment(false);

    if (index==m_project.m_activeBoard) {
        emit documentReplaced();
        m_partObjectId.clear();
        m_selectedEdge=m_selectedNode=-1;
    }
    m_project.erase(index);
    emit boardsChanged();
    emit changed();
    setHint(QStringLiteral("已删除画板"));
    return true;
}

QJsonObject Backend::projectJson(bool includeActive) const
{
    return m_project.snapshot(includeActive,previewing()?&*m_previewBase:nullptr);
}

bool Backend::saveTo(const QString &path, bool confirmMigration)
{
    const bool migrating=needsMigration(QUrl::fromLocalFile(path));
    if (migrating && !confirmMigration) return false;
    const QJsonDocument document(projectJson());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const auto bytes = document.toJson(QJsonDocument::Indented);
    if (file.write(bytes)!=bytes.size() || !file.commit()) return false;
    if (migrating) m_project.legacySourcePath.clear();
    return true;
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
    bool legacy=false;
    for (const auto &board : boards) {
        const auto data = board.toObject();
        if (!data.value("items").isArray()) return false;
        for (const auto &item : data.value("items").toArray()) {
            if (!item.isObject()) return false;
            if (!legacy) legacy=item.toObject().contains("constraintSource");
        }
        Document sheet;
        sheet.fromJson(data);
        sheet.clearSelection();
        sheet.resetHistory();
        loaded.append(std::move(sheet));
    }
    emit documentReplaced();
    m_project.m_customName=obj.value("name").toString().trimmed();
    m_project.m_documentName=m_project.m_customName.isEmpty() ? (path==draftPath() ? QStringLiteral("未命名工程") : QFileInfo(path).completeBaseName()) : m_project.m_customName;
    emit documentMetaChanged();
    m_project.replace(std::move(loaded),active);
    m_project.legacySourcePath=legacy && path!=draftPath() ? QFileInfo(path).absoluteFilePath() : QString{};
    m_partObjectId.clear();
    m_selectedEdge=m_selectedNode=-1;
    emit boardsChanged();
    emit changed();
    return true;
}

bool Backend::exportTo(const QString &path, const QString &scope, int dpi, bool transparentBackground,
                       const QRectF &crop)
{
    return writeArtwork(previewing()?*m_previewBase:m_project.m_document,m_project.m_documentName,path,scope,dpi,transparentBackground,crop);
}

void Backend::seedDemo()
{
    m_project.m_documentName = QStringLiteral("棱镜色散研究");
    m_project.m_document = Document();

    if (openExample(QStringLiteral("00-棱镜色散研究"))) {
        m_project.m_documentName = QStringLiteral("棱镜色散研究");
        QVector<QString> prismIds;
        for (const auto &item : m_project.m_document.items)
            if (item.group == "prism") prismIds.append(item.id);
        m_project.m_document.setSelection(prismIds);
        return;
    }
    Item title;
    title.kind = Kind::Text;
    title.text = QStringLiteral("Dispersion of light");
    title.pos = QPointF(42, 60);
    title.fontKey = QStringLiteral("serif");
    title.fontSize = 54;
    title.stroke = QColor(QStringLiteral("#233454"));
    m_project.m_document.add(title);

    Item prism;
    prism.kind = Kind::Symbol;
    prism.symbol = QStringLiteral("三棱镜");
    prism.pos = QPointF(335, 150);
    prism.size = 4.5;
    prism.stroke = QColor(QStringLiteral("#344763"));
    prism.width = 1.7;
    prism.fill = QColor(QStringLiteral("#D6EBF4"));
    m_project.m_document.add(prism);

    for (int i = 0; i < 6; ++i) {
        Item beam;
        beam.kind = Kind::Arrow;
        beam.points = QPolygonF{QPointF(0, 0), QPointF(300, 27.0 + i * 22.0)};
        beam.pos = QPointF(502, 269);
        beam.stroke = QColor(QStringList{QStringLiteral("#8250CE"), QStringLiteral("#2696E3"),
                                        QStringLiteral("#23BE8A"), QStringLiteral("#F4CC22"),
                                        QStringLiteral("#FF8F25"), QStringLiteral("#F24454")}.at(i));
        beam.width = 6;
        m_project.m_document.add(beam);
    }
    m_project.m_document.clearSelection();
    m_project.m_document.resetHistory();
    setHint(QStringLiteral("已载入棱镜色散示例"));
    emit changed();
}

} // namespace trace
