#include "services/library.h"
#include "core/document.h"
#include <QDir>
#include <QFile>
#include <utility>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>

namespace trace {
namespace {
constexpr int maxBytes=16*1024*1024;

QVariantMap failure(const QString &message)
{
    return {{"ok",false},{"error",message}};
}

bool validName(const QString &name)
{
    if(name.isEmpty() || name.size()>80 || name=="." || name=="..") return false;
    for(auto c:name)
        if(c=='/' || c=='\\' || c.category()==QChar::Other_Control) return false;
    return true;
}

// A library entry owns a self-contained graph. Never retain links to another project.
QStringList copyGraph(Document &target,const Document &source,QPointF delta)
{
    const auto ids=target.copySelectedFrom(source,delta);
    QHash<QString,QString> remap;
    int index=0;
    for(const auto &item:source.items)
        if(item.selected) remap.insert(item.id,ids.at(index++));
    for(auto &item:target.items) if(item.selected) {
        item.startId=remap.value(item.startId);
        item.endId=remap.value(item.endId);
    }
    return ids;
}

bool validEntry(const QJsonObject &entry)
{
    const auto items=entry.value("items").toArray();
    if(items.isEmpty() || items.size()>10000) return false;
    QSet<QString> ids;
    for(const auto &value:items) {
        const auto item=value.toObject();
        const auto id=item.value("id").toString();
        const auto type=item.value("type").toString();
        if(id.isEmpty() || ids.contains(id) || kindName(kindFromName(type))!=type ||
           !item.value("x").isDouble() || !item.value("y").isDouble()) return false;
        ids.insert(id);
    }
    // copySelectedFrom recursively clones ancestry. Reject cycles and excessive depth.
    const auto groups=entry.value("groups").toObject();
    for(auto it=groups.constBegin();it!=groups.constEnd();++it) {
        auto id=it.key();
        int depth=0;
        while(!id.isEmpty()) {
            if(++depth>128 || !groups.value(id).isObject()) return false;
            id=groups.value(id).toObject().value("parent").toString();
        }
    }
    return true;
}
}

QVariantMap libraryCommand(Document &doc,const QVariantMap &request)
{
    const auto action=request.value("action","list").toString();
    const auto raw=request.value("name");
    const auto name=raw.toString().trimmed().normalized(QString::NormalizationForm_C);
    const bool write=action=="save" || action=="delete";
    if(!write && action!="list" && action!="place") return failure("未知元件库操作");
    if(action!="list" && (raw.typeId()!=QMetaType::QString || !validName(name)))
        return failure("请输入 1 至 80 字的元件名称，不能含路径分隔符或控制字符");
    if(action=="save" && (doc.selection.isEmpty() || doc.selection.size()>10000))
        return failure("请选择 1 至 10000 个图形");

    auto dir=qEnvironmentVariable("SCISKETCH_DATA_DIR");
    if(dir.isEmpty()) dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if(dir.isEmpty() || (write && !QDir().mkpath(dir))) return failure("无法访问本机元件目录");
    const auto path=QDir(dir).filePath("library.json");
    QLockFile lock(path+".lock");
    if(write && !lock.tryLock(0)) return failure("本机元件库正忙或不可写");
    QFile file(path);
    QJsonObject entries;
    if(file.exists()) {
        if(!file.open(QIODevice::ReadOnly)) return failure(file.errorString());
        const auto bytes=file.read(maxBytes+1);
        if(file.error()!=QFileDevice::NoError || bytes.size()>maxBytes) return failure("元件库读取失败或文件过大");
        const auto root=QJsonDocument::fromJson(bytes).object();
        if(root.value("version").toInt()!=1 || !root.value("entries").isObject())
            return failure("本机元件库格式错误，原文件已保留");
        entries=root.value("entries").toObject();
        file.close();
    }
    if(action=="list") return {{"ok",true},{"names",entries.keys()}};
    if(action=="save") {
        if(entries.contains(name)) return failure("已有同名元件，请更换名称");
        Document sample;
        copyGraph(sample,doc,{});
        const auto entry=sample.toJson();
        if(!validEntry(entry)) return failure("元件结构无效或嵌套过深");
        entries.insert(name,entry);
    } else if(!entries.contains(name)) return failure("找不到该元件");
    else if(action=="delete") entries.remove(name);
    else {
        const auto location=QJsonObject::fromVariantMap(request);
        const auto x=location.value("x"),y=location.value("y");
        if(!x.isDouble() || !y.isDouble() || !std::isfinite(x.toDouble()) || !std::isfinite(y.toDouble()) ||
           std::abs(x.toDouble())>1e9 || std::abs(y.toDouble())>1e9)
            return failure("请提供有效的画布坐标 x、y");
        const auto entry=entries.value(name).toObject();
        if(!validEntry(entry)) return failure("元件数据无效");
        Document sample;
        sample.fromJson(entry);
        QStringList selected;
        for(const auto &item:std::as_const(sample.items)) selected.append(item.id);
        sample.setSelection(selected);
        if(sample.selection.size()!=selected.size()) return failure("元件包含不可编辑的图形");
        const auto offset=QPointF(x.toDouble(),y.toDouble())-sample.selectionBounds().center();
        const auto ids=copyGraph(doc,sample,offset);
        return {{"ok",true},{"ids",ids}};
    }

    const auto bytes=QJsonDocument(QJsonObject{{"version",1},{"entries",entries}}).toJson(QJsonDocument::Compact);
    if(bytes.size()>maxBytes) return failure("本机元件库超出 16 MiB 容量");
    QSaveFile output(path);
    if(!output.open(QIODevice::WriteOnly) || output.write(bytes)!=bytes.size() || !output.commit())
        return failure(output.errorString());
    return {{"ok",true},{"names",entries.keys()}};
}
}
