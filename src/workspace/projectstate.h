#pragma once
#include "core/document.h"
#include "tools/pathsession.h"
#include <QUrl>

namespace trace {
// The active slot is moved out of the vector while it is being edited.
class ProjectState {
public:
    void activate(int index);
    void erase(int index);
    void replace(QVector<Document> sheets,int active);
    QUuid key(int index) const {
        return index==m_activeBoard ? m_document.boardId : m_boards.at(index).boardId;
    }
    QJsonObject snapshot(bool includeActive,const Document *committed=nullptr) const;
    Document m_document;
    ToolSessions m_sessions;
    QVector<Document> m_boards{Document{}};
    int m_activeBoard = 0;
    QUrl m_file;
    QString legacySourcePath;
    QString m_documentName = QStringLiteral("未命名工程");
    QString m_customName;
    QJsonObject m_saved;
    QUuid projectId=QUuid::createUuid();
};
}
