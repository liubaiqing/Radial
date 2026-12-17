#pragma once
#include <QLineF>
#include <QStringList>
#include <QtMath>
#include <optional>

namespace trace {
// All measurements are in scene units. Screen Y grows downwards.
struct Precision {
    enum Kind { None, Line, Box, Ellipse, Radius, Side, Move, Cut };
    Kind kind=None;
    QPointF origin, freeEnd;
    int field=-1;
    QString buffer;
    std::optional<double> fixed[2];
    bool released=false;

    static Kind classify(const QString &tool,const QString &symbol) {
        if (tool=="line" || tool=="arrow" || tool=="pen") return Line;
        if (tool=="rect") return Box;
        if (tool=="ellipse") return Ellipse;
        if (tool=="select") return Move;
        if (tool=="place") {
            if (symbol=="标准圆形") return Radius;
            if (symbol=="标准正方形") return Side;
            if (symbol=="普通长方形") return Box;
        }
        return None;
    }
    int count() const { return kind==Radius || kind==Side || kind==Cut ? 1 : 2; }
    bool angle(int i) const { return kind==Cut || (kind==Line && i==1); }
    double value(int i) const {
        if (fixed[i]) return *fixed[i];
        const auto d=freeEnd-origin;
        if (angle(i)) return qRadiansToDegrees(std::atan2(-d.y(),d.x()));
        if (kind==Line || kind==Radius) return QLineF(origin,freeEnd).length();
        if (kind==Side) return qMax(qAbs(d.x()),qAbs(d.y()));
        const double n=i ? d.y() : d.x();
        return kind==Move ? n : qAbs(n)/(kind==Ellipse ? 2 : 1);
    }
    QPointF end() const {
        if (kind==Move) return origin+QPointF(value(0),value(1));
        if (kind==Line || kind==Cut) {
            const double len=kind==Cut ? QLineF(origin,freeEnd).length() : value(0);
            const double a=qDegreesToRadians(value(kind==Line ? 1 : 0));
            return origin+QPointF(len*qCos(a),-len*qSin(a));
        }
        const auto d=freeEnd-origin;
        const auto size=QPointF(value(0),count()==1 ? value(0) : value(1));
        return origin+QPointF(d.x()<0?-size.x():size.x(),d.y()<0?-size.y():size.y())*(kind==Ellipse?2:1);
    }
    bool valid() const {
        for(int i=0;i<count();++i)
            if(!angle(i) && kind!=Move && value(i)<=0) return false;
        return buffer.isEmpty() || fixed[field].has_value();
    }
    void type(int key) {
        if (field<0) field=0;
        if (key==Qt::Key_Backspace) buffer.chop(1);
        else if (key==Qt::Key_Minus && (angle(field)||kind==Move)) {
            if(buffer.startsWith('-')) buffer.remove(0,1); else buffer.prepend('-');
        } else if (key==Qt::Key_Period && !buffer.contains('.')) buffer+='.';
        else if (key>=Qt::Key_0 && key<=Qt::Key_9 && buffer.size()<14) buffer+=QChar(key);
        bool ok=false;
        const double n=buffer.toDouble(&ok);
        fixed[field].reset();
        if(ok && qAbs(n)<=1000000) fixed[field]=n;
    }
    QString label(int i) const {
        if(angle(i)) return "角度";
        switch(kind){
        case Line:return "长度";
        case Box:return i?"高":"宽";
        case Move:return i?"ΔY":"ΔX";
        case Radius:return "半径";
        case Side:return "边长";
        case Ellipse:return i?"纵半轴":"横半轴";
        default:return {};
        }
    }
};
}
