#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainterPath>
#include <QString>
#include <QStringList>

#include "textbook_data.h"

namespace trace {

// 104 个教材母版：由 tools/compile_tikz.py 从 components/tikz/library.tex 生成
inline const QJsonObject &masters()
{
    static const QJsonObject data = QJsonDocument::fromJson(textbookData).object();
    return data;
}

// 母版几何解释器：M/L/C/Q/E/R/Z 指令，F 表示该子路径参与实心填充
inline void readMasters(const QJsonArray &parts, double scale, QPainterPath &outline, QPainterPath &ink)
{
    for (const QJsonValue &part : parts) {
        QPainterPath path;
        bool filled = false;
        for (const QJsonValue &nodeValue : part.toArray()) {
            const QJsonArray node = nodeValue.toArray();
            const QString op = node.at(0).toString();
            auto n = [&](int i) { return scale * node.at(i).toDouble(); };
            if (op == QLatin1String("M"))
                path.moveTo(n(1), n(2));
            else if (op == QLatin1String("L"))
                path.lineTo(n(1), n(2));
            else if (op == QLatin1String("C"))
                path.cubicTo(n(1), n(2), n(3), n(4), n(5), n(6));
            else if (op == QLatin1String("Q"))
                path.quadTo(n(1), n(2), n(3), n(4));
            else if (op == QLatin1String("E"))
                path.addEllipse(QRectF(n(1), n(2), n(3), n(4)));
            else if (op == QLatin1String("R"))
                path.addRoundedRect(QRectF(n(1), n(2), n(3), n(4)), n(5), n(5));
            else if (op == QLatin1String("Z"))
                path.closeSubpath();
            else if (op == QLatin1String("F"))
                filled = true;
        }
        if (filled)
            ink.addPath(path);
        outline.addPath(path);
    }
}

inline QStringList componentNames()
{
    QStringList names = masters().keys();
    names.sort();
    return names;
}

inline QString groupOf(const QString &name)
{
    return masters().value(name).toObject().value(QStringLiteral("group")).toString();
}

// 分类名 → 元件名，保持 11 个真实学科分组
inline QMap<QString, QStringList> componentGroups()
{
    QMap<QString, QStringList> groups;
    const QJsonObject &all = masters();
    for (auto it = all.begin(); it != all.end(); ++it)
        groups[it.value().toObject().value(QStringLiteral("group")).toString()].append(it.key());
    for (auto &list : groups)
        list.sort();
    return groups;
}

} // namespace trace
