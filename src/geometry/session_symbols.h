#pragma once

// 原型内嵌的「常用」会话元件（60×55 视口），按设计稿逐个抄录，
// 与 104 个 TikZ 母版互补：三棱镜、单摆、球棍模型等母版里没有的图形由此提供。
// 每个元件由若干子路径组成，可各自带描边/填充/线宽/虚线。

#include <QColor>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

namespace trace {

inline const QJsonObject &sessionSymbols()
{
    static const QJsonObject data = [] {
        const char *raw = R"JSON({
 "三棱镜": {"w":60,"h":55,"parts":[
   {"d":"m8 44 23-37 22 36-7 5-38 0Z M31 7l-2 33 17 8 M8 44l21-4 24 3","fill":"#d9eff6","stroke":"#354664","w":1.7}
 ]},
 "凸透镜": {"w":60,"h":60,"parts":[
   {"d":"M30 5Q10 30 30 55Q50 30 30 5Z","fill":"#cdeaf4","stroke":"#334562","w":2},
   {"d":"M2 30h56","stroke":"#58698a","w":1,"dash":"4 3"}
 ]},
 "平面镜": {"w":60,"h":60,"parts":[
   {"d":"M22 4v51","stroke":"#34435e","w":2},
   {"d":"m22 10 10-7m-10 15 10-7m-10 15 10-7m-10 15 10-7m-10 15 10-7m-10 15 10-7","stroke":"#34435e","w":2}
 ]},
 "单摆": {"w":60,"h":60,"parts":[
   {"d":"M11 6h31m-8 0L17 43","stroke":"#34435e","w":2},
   {"d":"M34 8v39M18 45q8 5 17 4","stroke":"#8a809a","w":1.2,"dash":"3 2"},
   {"d":"M10 44a6 6 0 1 0 12 0a6 6 0 1 0 -12 0Z","fill":"#d2eaf5","stroke":"#34435e","w":2}
 ]},
 "坐标轴": {"w":60,"h":60,"parts":[
   {"d":"M28 36V5m0 31 26 9m-26-9L5 50M24 12l4-7 4 7m15 28 7 5-8 2M8 43l-3 7 9-1","stroke":"#34435e","w":2}
 ]},
 "正弦曲线": {"w":60,"h":60,"parts":[
   {"d":"M7 8v43M3 30h54","stroke":"#34435e","w":1.8},
   {"d":"M7 30Q19-6 30 30T54 30","stroke":"#8660ce","w":2.4}
 ]},
 "苯环": {"w":60,"h":60,"parts":[
   {"d":"m30 6 20 12v24L30 54 10 42V18Z M30 12l15 9m0 16-15 10m-14-9V22","stroke":"#34435e","w":2}
 ]},
 "球棍模型": {"w":60,"h":60,"parts":[
   {"d":"m10 44 17-15 20 11m-20-11 9-19","stroke":"#34435e","w":2},
   {"d":"M3 44a7 7 0 1 0 14 0a7 7 0 1 0 -14 0Z","fill":"#d7eaf5","stroke":"#34435e","w":2},
   {"d":"M40 40a7 7 0 1 0 14 0a7 7 0 1 0 -14 0Z","fill":"#d7eaf5","stroke":"#34435e","w":2},
   {"d":"M30 10a6 6 0 1 0 12 0a6 6 0 1 0 -12 0Z","fill":"#d97964","stroke":"#34435e","w":2},
   {"d":"M18 29a9 9 0 1 0 18 0a9 9 0 1 0 -18 0Z","fill":"#c2dfec","stroke":"#34435e","w":2}
 ]}
})JSON";
        return QJsonDocument::fromJson(raw).object();
    }();
    return data;
}

inline bool isSessionSymbol(const QString &name)
{
    return sessionSymbols().contains(name);
}

inline QStringList sessionSymbolNames()
{
    return sessionSymbols().keys();
}

} // namespace trace
