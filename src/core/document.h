#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QVector>

#include "core/item.h"

namespace trace {

class Document
{
public:
    Document();

    QVector<Item> items;
    QRectF board{0, 0, 900, 520};
    QJsonArray artboards;
    QSet<QString> selection;

    // ---- 绘制 ----
    void paint(QPainter *painter, bool withSelection) const;
    void paintItem(QPainter *painter, const Item &item) const;

    // ---- 查询 ----
    Item *find(const QString &id);
    const Item *find(const QString &id) const;
    QVector<Item *> selectedItems();
    QRectF selectionBounds() const;
    Item *hitTest(const QPointF &point, double tolerance = 6.0);
    QVector<QString> hitTestAll(const QPointF &point, double tolerance = 6.0);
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

    // ---- 序列化 ----
    QJsonObject toJson(bool withSelection = false) const;
    void fromJson(const QJsonObject &object);
    QJsonArray selectionJson() const;

    // ---- 历史：栈里存的是「变更后」的完整状态 ----
    QJsonObject state() const;
    void load(const QJsonObject &state);
    void pushState();          // 每次改动完成后调用
    bool undo();
    bool redo();
    bool canUndo() const { return m_cursor > 0; }
    bool canRedo() const { return m_cursor + 1 < m_history.size(); }
    void resetHistory();

    QString lastHint;

private:
    int m_serial = 1;
    QVector<QJsonObject> m_history;
    int m_cursor = -1;
};

} // namespace trace
