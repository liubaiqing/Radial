#pragma once
#include <QtWidgets>
#include "circuits.h"
#include "textbook.h"

inline const QJsonObject &circuitMasters(){
    static const auto masters=QJsonDocument::fromJson(circuitData).object();
    return masters;
}

inline const QMap<QString,QStringList> &componentGroups(){
    static const auto groups=[] { QMap<QString,QStringList> result{
        {"通用",{"路径","引线","矩形","椭圆","尺寸线"}},
        {"物理",{"圆柱","环形微元","通量箭头","截面","透镜","弹簧","滑轮","斜面","光线","凹透镜","平面镜"}},
        {"电路",circuitMasters().keys()},
        {"化学",{"烧瓶","冷凝管","苯环","双键","三键","试管","支架","弯箭","锥形瓶","烧杯","单键"}},
        {"数学",{"坐标轴","点","交点","垂线","函数曲线","直角标记","角弧"}}
    };
    result["连接与箭头"]={"单向箭头","双向箭头","虚线","三维坐标轴"};
    const auto &extra=textbookMasters();
    for(auto it=extra.begin();it!=extra.end();++it)result[it.value().toObject()["group"].toString()].append(it.key());
    return result;}();
    return groups;
}

inline QStringList componentNames(){
    QStringList names;
    for(const auto &group:componentGroups())names.append(group);
    return names;
}
