#pragma once
#include "textbook_data.h"
#include <QtWidgets>
inline const QJsonObject &textbookMasters(){
    static const auto data=QJsonDocument::fromJson(textbookData).object();
    return data;
}
inline void readTextbookPath(const QJsonArray &parts,double size,QPainterPath &outline,QPainterPath &ink){
    for(auto part:parts){
        QPainterPath path;bool fill=false;
        for(auto node:part.toArray()){
            auto v=node.toArray();auto op=v[0].toString();
            auto n=[&](int i){return size*v[i].toDouble();};
            if(op=="M")path.moveTo(n(1),n(2));
            else if(op=="L")path.lineTo(n(1),n(2));
            else if(op=="C")path.cubicTo(n(1),n(2),n(3),n(4),n(5),n(6));
            else if(op=="Q")path.quadTo(n(1),n(2),n(3),n(4));
            else if(op=="E")path.addEllipse(n(1),n(2),n(3),n(4));
            else if(op=="R")path.addRoundedRect(n(1),n(2),n(3),n(4),n(5),n(5));
            else if(op=="Z")path.closeSubpath();
            else if(op=="F")fill=true;
        }
        if(fill)ink.addPath(path);
        outline.addPath(path);
    }
}
