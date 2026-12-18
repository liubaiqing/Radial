#include "qmlapi/backend.h"
#include "commands/registry.h"
#include "geometry/textbook.h"
#include "geometry/session_symbols.h"
#include "branding.h"
#include <QJsonArray>
#include <QLineF>
#include <QFileInfo>
namespace trace {
QVariantMap Backend::queryCommand(const QVariantMap &request)
{
    const auto op=request.value("op").toString();
    if (op=="catalog") {
        const auto name=request["name"].toString();
        if (!name.isEmpty() && !masters().contains(name) && !isSessionSymbol(name) && !Item::mathShapes().contains(name))
            return {{"ok",false},{"error","元件不存在"}};
        QVariantMap reply{{"ok",true},{"subjects",componentCatalog()}};
        if (!name.isEmpty()) reply["preview"]=componentPreview(name);
        if (request.contains("query")) reply["matches"]=searchComponents(request["query"].toString());
        return reply;
    }
    if (op == QLatin1String("list")) {
        QVariantList list;
        for (const Item &item : m_project.m_document.items)
            list.append(item.toJson(true).toVariantMap());
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("items"), list},
                           {"boardCount",boardCount()},{"activeBoard",activeBoard()}};
    }
    if (op == QLatin1String("help")) {
        QVariantMap usage;
        for (auto it=commands::registry().cbegin();it!=commands::registry().cend();++it)
            usage.insert(it.key(),it->parameters);
        QVariantMap categories;
        const QMap<QString, QStringList> groups = componentGroups();
        for (auto it = groups.begin(); it != groups.end(); ++it)
            categories.insert(it.key(), it.value());
        return QVariantMap{
            {QStringLiteral("ok"), true},
            {QStringLiteral("protocol"), 2},
            {QStringLiteral("application"), brand::title},
            {"operations",commands::registry().keys().join(' ')},
            {"commands",commands::describe()},
            {"version",QStringLiteral(TRACE_VERSION)},
            {"usage",usage},
            {QStringLiteral("types"), QStringLiteral("path line pen curve rect ellipse arrow text formula symbol")},
            {QStringLiteral("fields"), QStringLiteral(
                 "id type x y w h points quad text size font bold italic spacing objectOpacity lineParameters stroke fill width flip z group "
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
        const Item *item = m_project.m_document.find(id);
        if (!item)
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("未知对象 ID：%1").arg(id)}};
        return QVariantMap{{QStringLiteral("ok"), true},
                           {QStringLiteral("item"), item->toJson(true).toVariantMap()}};
    }
    if (op == QLatin1String("info")) {
        return QVariantMap{{QStringLiteral("ok"), true},
                           {"name",m_project.m_documentName},{"path",m_project.m_file.toLocalFile()},{"dirty",dirty()},
                           {"canUndo",canUndo()},{"canRedo",canRedo()},
                           {QStringLiteral("count"), itemCount()},
                           {"boardCount",boardCount()},{"activeBoard",activeBoard()}};
    }

    return {{"ok",false},{"error","未知操作"}};
}
}
