#pragma once
#include "commands/registry.h"
#include "qmlapi/backend.h"
#include <QElapsedTimer>

namespace trace {
// No observer, timer, or history of the live workspace sees staged edits.
class EditBatch {
    Backend staged;
    QVariantList inputs, results;
    QVariantMap failure;
    const quint64 base;
public:
    EditBatch(Backend &owner,QVariantList commands)
        : inputs(std::move(commands)), base(owner.revision)
    {
        staged.blockSignals(true);
        staged.m_document=owner.m_document;
        staged.m_document.m_staging=true;
        staged.m_partObjectId=owner.m_partObjectId;
        staged.m_selectedEdge=owner.m_selectedEdge;
        staged.m_selectedNode=owner.m_selectedNode;
        if (inputs.isEmpty()) failure={{"ok",false},{"error","缺少批量命令"}};
    }
    bool current(const Backend &b) const { return b.revision==base; }
    bool step() {
        static const QSet<QString> edits={"stroke","part","rotate","transform","layers","add",
            "update","select","remove","group","ungroup","copy","flip","layer","align","cut","nudge"};
        QElapsedTimer timer;
        timer.start();
        while (failure.isEmpty() && results.size()<inputs.size()) {
            const auto sub=commands::normalize(inputs.at(results.size()).toMap());
            auto reply=edits.contains(sub.value("op").toString()) ? staged.execute(sub)
                 : QVariantMap{{"ok",false},{"error","批处理只支持图形编辑"}};
            if (!reply.value("ok").toBool()) {
                failure=reply;
                failure["index"]=results.size();
                return true;
            }
            results.append(reply);
            if (timer.elapsed()>=4 && results.size()<inputs.size()) return false;
        }
        return true;
    }
    QVariantMap commit(Backend &owner) {
        if (!failure.isEmpty()) return failure;
        if (!current(owner)) return {{"ok",false},{"code","STATE_CONFLICT"},{"error","工作区状态已发生变化"}};
        staged.m_document.m_staging=false;
        owner.m_document=std::move(staged.m_document);
        owner.m_partObjectId=staged.m_partObjectId;
        owner.m_selectedEdge=staged.m_selectedEdge;
        owner.m_selectedNode=staged.m_selectedNode;
        auto reply=owner.finishOk(QStringLiteral("已应用 %1 条编辑").arg(results.size()));
        reply["results"]=results;
        return reply;
    }
};
} // namespace trace
