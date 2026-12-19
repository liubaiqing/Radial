#pragma once

#include <optional>
#include <QFileInfo>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include "core/document.h"
#include "workspace/projectstate.h"

namespace trace {

struct SelectionDrag;
class Backend : public QObject
{
    Q_OBJECT
    friend class EditBatch;
    Q_PROPERTY(int itemCount READ itemCount NOTIFY changed)
    Q_PROPERTY(bool hasCutTarget READ hasCutTarget NOTIFY changed)
    Q_PROPERTY(bool alignLast READ alignLast WRITE setAlignLast NOTIFY alignLastChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY changed)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY changed)
    Q_PROPERTY(bool selectionHasGroup READ selectionHasGroup NOTIFY changed)
    Q_PROPERTY(bool clipboardHasItems READ clipboardHasItems NOTIFY changed)
    Q_PROPERTY(QString selectionLabel READ selectionLabel NOTIFY changed)
    Q_PROPERTY(QString selectionSize READ selectionSize NOTIFY changed)
    Q_PROPERTY(QString selectionStroke READ selectionStroke NOTIFY changed)
    Q_PROPERTY(QString selectionFill READ selectionFill NOTIFY changed)
    Q_PROPERTY(QString documentName READ documentName NOTIFY documentMetaChanged)
    Q_PROPERTY(int boardCount READ boardCount NOTIFY boardsChanged)
    Q_PROPERTY(int activeBoard READ activeBoard NOTIFY boardsChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString hint READ hint NOTIFY hintChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    const QUuid sessionId=QUuid::createUuid();
    quint64 revision=0;
    bool alignLast() const { return m_alignLast; }
    void setAlignLast(bool value) {
        if (m_alignLast==value) return;
        m_alignLast=value;
        workspaceChanged();
        emit alignLastChanged();
    }
    Q_INVOKABLE void workspaceChanged() { ++revision; }
    QVariantMap identity() const {
        return {{"sessionId",sessionId.toString(QUuid::WithoutBraces)},
                {"projectId",m_project.projectId.toString(QUuid::WithoutBraces)},
                {"boardId",m_project.m_document.boardId.toString(QUuid::WithoutBraces)},
                {"revision",revision}};
    }

    void addDrawnItem(Item item);
    QUuid boardKey(int i) const { return m_project.key(i); }
    Q_INVOKABLE QStringList pendingPaths() const;
    Q_INVOKABLE bool resolvePaths(bool complete);
    Q_INVOKABLE bool pendingOnBoard(int i) const {
        return i>=0 && i<boardCount() && m_project.m_sessions.contains(boardKey(i));
    }
    PathSession activePath() const { return m_project.m_sessions.value(m_project.m_document.boardId); }
    Q_SIGNAL void pathRecorded(QUuid id,bool pending);
    void recordPath(PathSession path) {
        if (path.anchors.isEmpty()) m_project.m_sessions.remove(m_project.m_document.boardId);
        else m_project.m_sessions.insert(m_project.m_document.boardId,std::move(path));
        emit pathRecorded(m_project.m_document.boardId,m_project.m_sessions.contains(m_project.m_document.boardId));
    }
    Q_SIGNAL void pathsResolved();

    const Document &document() const { return m_project.m_document; }

    Q_INVOKABLE QVariantMap command(const QVariantMap &request);
    Q_INVOKABLE QVariantList searchComponents(const QString &query) const;
    Q_INVOKABLE QVariantMap componentCatalog() const;
    Q_INVOKABLE QStringList commonComponents() const;
    Q_INVOKABLE QStringList subjectOrder() const;
    Q_INVOKABLE QVariantMap componentPreview(const QString &name) const;
    Q_INVOKABLE QVariantList layerList() const;
    Q_INVOKABLE void selectLayers(const QStringList &ids);
    Q_INVOKABLE bool setLayerFlag(const QString &id,const QString &flag,bool value);
    Q_INVOKABLE bool renameLayer(const QString &id,const QString &name);
    Q_INVOKABLE bool moveLayer(const QString &id,const QString &target,const QString &placement);
    Q_INVOKABLE bool deleteLayers(const QStringList &ids);
    Q_INVOKABLE QVariantMap selectionInfo() const;
    Q_INVOKABLE QVariantMap selectedPathAction() const;
    Q_INVOKABLE QVariantMap partInfo() const;
    Q_INVOKABLE bool selectPart(const QString &id, int edge = 0, int node = -1);
    Q_INVOKABLE void clearPartSelection();
    Q_INVOKABLE void pickPart(int edge, int node);
    Q_INVOKABLE bool editPart(const QVariantMap &fields);
    Q_INVOKABLE bool editObjectStroke(const QVariantMap &fields);
    Q_INVOKABLE bool beginPropertyAdjustment();
    Q_INVOKABLE bool previewPropertyAdjustment(const QString &target,const QVariantMap &fields);
    Q_INVOKABLE void finishPropertyAdjustment(bool commit);
    Q_INVOKABLE void rotateSelection(double degrees);
    Q_PROPERTY(int maxPolygonSides READ maxPolygonSides CONSTANT)
    int maxPolygonSides() const { return Item::maxPolygonSides; }
    bool previewPart(const QVariantMap &fields);
    void commitPartPreview();
    Q_SIGNAL void partPreviewChanged();
    struct PartSelection {
        QString id;
        int edge = -1;
        int node = -1;
    };
    PartSelection selectedPart() const;

    // 文件与草稿（QML 用 FileDialog 拿 URL，这里负责落盘）
    bool previewing() const { return m_previewBase.has_value(); }
    void beginPreview() { if (!m_previewBase) m_previewBase=m_project.m_document; }
    void finishPreview(bool commit);
    Q_INVOKABLE bool dirty() const { return m_project.m_saved != projectJson(false); }
    Q_INVOKABLE void addBoard();
    Q_INVOKABLE bool switchBoard(int index);
    Q_INVOKABLE bool deleteBoard(int index);
    Q_INVOKABLE QRectF contentBounds() const { return m_project.m_document.contentBounds(); }
    int boardCount() const { return m_project.m_boards.size(); }
    int activeBoard() const { return m_project.m_activeBoard; }
    Q_INVOKABLE QUrl currentFile() const { return m_project.m_file; }
    Q_INVOKABLE bool flushDraft() { return saveTo(draftPath()); }
    Q_INVOKABLE bool openFile(const QUrl &url);
    Q_INVOKABLE bool saveFile(const QUrl &url, bool confirmMigration=false);
    Q_INVOKABLE bool needsMigration(const QUrl &url) const;
    Q_INVOKABLE void reportProjectMessage(const QString &message) { setHint(message); }
    Q_INVOKABLE QVariantMap projectFileInfo(const QUrl &url) const;
    Q_INVOKABLE QVariantMap exportDestination(const QUrl &folder, const QString &naming,
                                              const QString &suffix) const;
    Q_INVOKABLE bool exportFile(const QUrl &url, const QString &scope, int dpi, bool transparent = false, const QRectF &crop = {});
    Q_INVOKABLE void newDocument();
    Q_INVOKABLE bool deleteProject(const QUrl &expectedFile);
    Q_INVOKABLE QUrl draftUrl() const;
    Q_INVOKABLE QString draftFolder() const { return QFileInfo(draftPath()).absolutePath(); }
    Q_INVOKABLE bool restoreDraft();
    Q_INVOKABLE QStringList examples() const;
    Q_INVOKABLE bool openExample(const QString &name);
    Q_INVOKABLE void scheduleDraftSave();
    QString draftPath() const;
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void seedDemo();
    bool saveTo(const QString &path, bool confirmMigration=false);
    Q_INVOKABLE bool openFrom(const QString &path);
    Q_INVOKABLE bool exportTo(const QString &path, const QString &scope, int dpi, bool transparentBackground, const QRectF &crop = {});

    int itemCount() const { return m_project.m_document.items.size(); }
    bool hasCutTarget() const { return m_project.m_document.hasCutTarget(); }
    bool hasSelection() const { return !m_project.m_document.selection.isEmpty(); }
    int selectedCount() const { return m_project.m_document.selection.size(); }
    bool selectionHasGroup() const;
    bool clipboardHasItems() const { return !m_clipboard.items.isEmpty(); }
    QString selectionLabel() const;
    QString selectionSize() const;
    QString selectionStroke() const;
    QString selectionFill() const;
    QString documentName() const { return m_project.m_documentName; }
    bool canUndo() const { return m_project.m_document.canUndo(); }
    bool canRedo() const { return m_project.m_document.canRedo(); }
    QString hint() const { return m_hint; }

    void setHint(const QString &hint);
    void commitDrag(const QVector<Item> &originals);
    void previewDrag(const SelectionDrag &,QPointF,bool,bool);
    bool dragPreviewActive() const { return m_dragPreview; }
    void selectCanvasTarget(const QString &id,bool toggle=false);
    void selectCanvasItems(const QVector<QString> &ids);
    bool selectionChangeOnly() const { return m_selectionOnly; }

signals:
    void libraryChanged();
    void changed();
    void alignLastChanged();
    void documentMetaChanged();
    void documentReplaced();
    void boardsChanged();
    void hintChanged();

private:
    bool m_alignLast=false;
    QString m_partObjectId;
    int m_selectedEdge = -1;
    int m_selectedNode = -1;
    QVariantMap projectCommand(const QVariantMap &request);
    QVariantMap layersCommand(const QVariantMap &request);
    QVariantMap clipboardCommand(const QVariantMap &request);
    QVariantMap geometryCommand(const QVariantMap &request);
    QVariantMap selectionCommand(const QVariantMap &request);
    QVariantMap itemsCommand(const QVariantMap &request);
    QVariantMap historyCommand(const QVariantMap &request);
    QVariantMap queryCommand(const QVariantMap &request);
    QVariantMap execute(const QVariantMap &request);
    QString insertSelectedItem(Item item);
    void publishAddition(const QString &id);
    QVariantMap applyAdd(const QVariantMap &request);
    QVariantMap applyUpdate(const QVariantMap &request);
    QVariantMap finishOk(const QString &hint);
    bool applyPart(const QVariantMap &fields, bool record);
    bool applyObjectStroke(const QVariantMap &fields,bool record);
    QVector<Item> m_adjustmentOriginals;
    PartSelection m_adjustmentPart;
    int m_adjustmentBoard=-1;
    bool m_adjustmentChanged=false;

    QJsonObject projectJson(bool includeActive = true) const;
    bool m_selectionOnly=false;
    bool m_dragPreview=false;
    std::optional<Document> m_previewBase;
    ProjectState m_project;
    Document m_clipboard;
    QTimer *m_draftTimer = nullptr;
    QString m_hint;
};

} // namespace trace
