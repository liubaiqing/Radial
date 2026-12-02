#pragma once
#include <QtWidgets>
#include "textbook.h"

inline const QMap<QString,QStringList> &componentGroups(){
    static const auto groups=[]{
        QMap<QString,QStringList> result;
        const auto &masters=textbookMasters();
        for(auto it=masters.begin();it!=masters.end();++it)
            result[it.value().toObject()["group"].toString()].append(it.key());
        return result;
    }();
    return groups;
}
inline QStringList componentNames(){
    QStringList names;
    for(const auto &group:componentGroups())names.append(group);
    return names;
}
