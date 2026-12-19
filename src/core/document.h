#pragma once
#include <QVariantMap>

#include <QJsonArray>
#include <QJsonObject>
#include <QHash>
#include <QPainter>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QVector>
#include <QUuid>

#include "core/item.h"

namespace trace {

class Document
{
public:
    friend class EditBatch;
    Document();
    QUuid boardId = QUuid::createUuid(); // Runtime identity survives history loads and slot swaps.

    QVector<Item> items;
    QSet<QString> selection;

    // ---- 绘制 ----
    using CutPieces = QHash<QString, QPair<Item,Item>>;
    bool canCut(const Item &item) const;
    bool hasCutTarget() const;
    CutPieces cutPreview(QPointF a,QPointF b,double gap,bool bordered=false) const;
    QStringList applyCut(const CutPieces &pieces);
    bool separateCutFrames() const { return m_cutSelection && selection.size()>1; }
    // ---- 查询 ----
    Item *find(const QString &id);
    const Item *find(const QString &id) const;
    QVector<Item *> selectedItems();
    QRectF selectionBounds() const;
    QRectF selectionGeometry() const;
    bool canGroupSelection() const {
        if (selection.size()<2) return false;
        return m_groups.isEmpty() || selectedLayers({}).size()>1;
    }
    QString alignmentIssue(bool distribute) const {
        if (selection.size()<(distribute?3:2)) return distribute?"至少选三个图形":"至少选两个图形";
        for (const auto &item:items)
            if (item.selected && !item.group.isEmpty()) return "请先取消编组";
        return {};
    }
    QString alignmentAnchor() const { return selection.contains(m_lastSelected) ? m_lastSelected : QString{}; }
    bool applySelectionFrame(const QVariantMap &frame);
    QRectF contentBounds() const;
    static bool hitsItem(const Item &item,const QPointF &point,double tolerance);
    const Item *hitTest(const QPointF &point, double tolerance = 6.0) const;
    QVector<QString> hitTestAll(const QPointF &point, double tolerance = 6.0) const;
    QString nextId();
    int indexOf(const QString &id) const;
    void moveToTop(const QVector<QString> &ids);
    void moveToBottom(const QVector<QString> &ids);
    void raise(const QVector<QString> &ids);
    void lower(const QVector<QString> &ids);

    // ---- 编辑 ----
    Item &add(Item item);
    void remove(const QString &id);
    void setSelection(const QVector<QString> &ids);
    void toggleSelection(const QString &id);
    void clearSelection();
    void refreshZ();
    QStringList groupSelected();
    QString ungroupSelected();
    struct LayerRow {
        QString id, parent, label, kind;
        int depth=0;
        bool group=false, expanded=false, selected=false;
        bool hidden=false, locked=false, effectivelyHidden=false, effectivelyLocked=false;
    };
    QVector<LayerRow> layerRows() const;
    bool hasLayerTargets() const { return !m_layerSelection.isEmpty(); }
    bool hasLayer(const QString &id) const { return m_groups.contains(id) || find(id); }
    bool isVisible(const Item &item) const;
    bool isEditable(const Item &item) const;
    QString outerGroup(const QString &id) const;
    QStringList layerItems(const QString &id) const;
    void selectLayers(const QStringList &ids);
    bool setLayerFlag(const QString &id,const QString &flag,bool value);
    bool renameLayer(const QString &id,const QString &name);
    bool moveLayer(const QString &id,const QString &target,const QString &placement);
    bool removeLayers(const QStringList &ids);
    void setItemGroup(const QString &id,const QString &group);
    QStringList copySelectedFrom(const Document &source,QPointF offset);

    // ---- 序列化 ----
    QJsonObject toJson(bool withSelection = false) const;
    void fromJson(const QJsonObject &object);
    QJsonArray selectionJson() const;

    // ---- 历史：栈里存的是「变更后」的完整状态 ----
    QJsonObject state() const;
    void load(const QJsonObject &state);
    void pushAppendState(const QString &id);
    void pushDragState(const QVector<Item> &originals);
    void pushState();          // 每次改动完成后调用
    bool undo();
    bool redo();
    bool canUndo() const { return m_cursor > 0; }
    bool canRedo() const { return m_cursor + 1 < m_history.size(); }
    void resetHistory();

    QString lastHint;

private:
    bool m_staging=false;
    struct LayerGroup {
        QString name, parent;
        bool hidden=false, locked=false, expanded=true;
    };
    QHash<QString,LayerGroup> m_groups;
    QHash<QString,QStringList> m_layerOrder;
    QString m_lastSelected;
    QSet<QString> m_layerSelection;
    bool m_cutSelection=false;
    QString layerParent(const QString &id) const;
    QStringList selectedLayers(const QStringList &ids) const;
    void restackLayers(const QStringList &ids,const QString &mode);
    void syncLayerOrder();
    QJsonObject withSelectionState(QJsonObject) const;
    void appendSnapshot(const QJsonObject &);
    void writeLayers(QJsonObject &object) const;
    void readLayers(const QJsonObject &object);
    void refreshLayerSelection();
    QString newGroupName() const;
    int m_serial = 1;
    QVector<QJsonObject> m_history;
    int m_cursor = -1;
};

} // namespace trace
