#pragma once

#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

#include "core/document.h"

namespace trace {

class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int itemCount READ itemCount NOTIFY changed)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY changed)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY changed)
    Q_PROPERTY(QString selectionLabel READ selectionLabel NOTIFY changed)
    Q_PROPERTY(QString selectionSize READ selectionSize NOTIFY changed)
    Q_PROPERTY(QString selectionStroke READ selectionStroke NOTIFY changed)
    Q_PROPERTY(QString selectionFill READ selectionFill NOTIFY changed)
    Q_PROPERTY(QString documentName READ documentName NOTIFY documentMetaChanged)
    Q_PROPERTY(QString documentTag READ documentTag NOTIFY documentMetaChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString hint READ hint NOTIFY hintChanged)
    Q_PROPERTY(int boardWidth READ boardWidth NOTIFY changed)
    Q_PROPERTY(int boardHeight READ boardHeight NOTIFY changed)

public:
    explicit Backend(QObject *parent = nullptr);

    Document &document() { return m_document; }
    const Document &document() const { return m_document; }

    Q_INVOKABLE QVariantMap command(const QVariantMap &request);
    Q_INVOKABLE QVariantList searchComponents(const QString &query) const;
    Q_INVOKABLE QVariantMap componentCatalog() const;
    Q_INVOKABLE QStringList commonComponents() const;
    Q_INVOKABLE QStringList subjectOrder() const;
    Q_INVOKABLE QVariantMap componentPreview(const QString &name) const;
    Q_INVOKABLE QVariantList layerList() const;
    Q_INVOKABLE QVariantMap selectionInfo() const;
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void seedDemo();
    Q_INVOKABLE bool saveTo(const QString &path);
    Q_INVOKABLE bool openFrom(const QString &path);
    Q_INVOKABLE bool exportTo(const QString &path, const QString &scope, int dpi, bool transparentBackground);

    int itemCount() const { return m_document.items.size(); }
    bool hasSelection() const { return !m_document.selection.isEmpty(); }
    int selectedCount() const { return m_document.selection.size(); }
    QString selectionLabel() const;
    QString selectionSize() const;
    QString selectionStroke() const;
    QString selectionFill() const;
    QString documentName() const { return m_documentName; }
    QString documentTag() const { return m_documentTag; }
    bool canUndo() const { return m_document.canUndo(); }
    bool canRedo() const { return m_document.canRedo(); }
    QString hint() const { return m_hint; }
    int boardWidth() const { return qRound(m_document.board.width()); }
    int boardHeight() const { return qRound(m_document.board.height()); }

    void setHint(const QString &hint);
    void touch() { emit changed(); }

signals:
    void changed();
    void documentMetaChanged();
    void hintChanged();

private:
    QVariantMap applyAdd(const QVariantMap &request, bool snapshot);
    QVariantMap applyUpdate(const QVariantMap &request);
    QVariantMap finishOk(const QString &hint);

    Document m_document;
    QString m_documentName = QStringLiteral("未命名研究");
    QString m_documentTag = QStringLiteral("插图 01");
    QString m_hint;
};

} // namespace trace
