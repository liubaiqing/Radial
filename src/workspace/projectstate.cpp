#include "workspace/projectstate.h"
#include <QJsonArray>
#include <utility>

namespace trace {
void ProjectState::activate(int index)
{
    Q_ASSERT(index>=0 && index<m_boards.size());
    std::swap(m_document,m_boards[m_activeBoard]);
    std::swap(m_document,m_boards[index]);
    m_activeBoard=index;
}

void ProjectState::erase(int index)
{
    m_sessions.remove(key(index));
    m_boards.removeAt(index);
    if (m_boards.isEmpty()) m_boards.append(Document{});
    if (index==m_activeBoard) {
        m_activeBoard=qMin(index,int(m_boards.size())-1);
        m_document=std::exchange(m_boards[m_activeBoard],Document{});
    } else if (index<m_activeBoard) --m_activeBoard;
}

void ProjectState::replace(QVector<Document> sheets,int active)
{
    Q_ASSERT(active>=0 && active<sheets.size());
    m_sessions.clear();
    projectId=QUuid::createUuid();
    m_boards=std::move(sheets);
    m_activeBoard=active;
    m_document=std::exchange(m_boards[active],Document{});
}

QJsonObject ProjectState::snapshot(bool includeActive,const Document *committed) const
{
    QJsonArray boards;
    for (int index=0;index<m_boards.size();++index)
        boards.append((index==m_activeBoard?(committed?*committed:m_document):m_boards.at(index)).toJson(false));
    QJsonObject project{{"version",3},{"boards",boards}};
    if (!m_customName.isEmpty()) project["name"]=m_customName;
    if (includeActive) project["activeBoard"]=m_activeBoard;
    return project;
}

}
