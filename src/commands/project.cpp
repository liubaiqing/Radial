#include "qmlapi/backend.h"
#include <QJsonArray>
#include <QLineF>

namespace trace {
QVariantMap Backend::projectCommand(const QVariantMap &request)
{
    const auto invalid=[](QString error){ return QVariantMap{{"ok",false},{"error",error}}; };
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
            !m_project.m_file.isEmpty() && request["path"].toString()==m_project.m_file.toLocalFile() && deleteProject(m_project.m_file))
            return {{"ok",true}};
        return invalid("请检查工程操作、示例名或当前文件路径及删除确认");
    }
    if (op=="renameProject") {
        const auto name=request.value("name").toString().trimmed();
        if (request.value("name").typeId()!=QMetaType::QString || name.isEmpty() || name.size()>160 ||
            name.contains('\n') || name.contains('\r') || name.contains(QChar::Null))
            return {{"ok",false},{"error","工程名须为 1 至 160 个字符的单行文字"}};
        m_project.m_documentName=m_project.m_customName=name;
        emit documentMetaChanged();
        emit changed();
        return {{"ok",true},{"name",name}};
    }
    if (op == QLatin1String("save")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        const bool confirmed=request["confirmMigration"].typeId()==QMetaType::Bool && request["confirmMigration"].toBool();
        if (needsMigration(QUrl::fromLocalFile(path)) && !confirmed)
            return {{"ok",false},{"code","MIGRATION_REQUIRED"},{"error","覆盖将移除旧几何约束，请另存或指定 confirmMigration:true"}};
        if (!saveTo(path,confirmed))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("保存失败：%1").arg(path)}};
        m_project.m_saved = projectJson(false);
        m_project.m_file = QUrl::fromLocalFile(path);
        if (m_project.m_customName.isEmpty()) m_project.m_documentName = QFileInfo(path).completeBaseName();
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已保存"));
    }
    if (op == QLatin1String("open")) {
        const QString path = request.value(QStringLiteral("path")).toString();
        if (!openFrom(path))
            return QVariantMap{{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), QStringLiteral("打开失败：%1").arg(path)}};
        m_project.m_saved = projectJson(false);
        m_project.m_file = QUrl::fromLocalFile(path);
        if (m_project.m_customName.isEmpty()) m_project.m_documentName = QFileInfo(path).completeBaseName();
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
        m_project.replace({Document{}},0);
        emit boardsChanged();
        m_project.m_file.clear();
        m_project.m_customName.clear();
        m_project.m_saved = projectJson(false);
        m_project.m_documentName = QStringLiteral("未命名工程");
        emit documentMetaChanged();
        return finishOk(QStringLiteral("已新建"));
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
    return invalid("未知操作");
}
} // namespace trace
