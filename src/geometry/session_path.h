#pragma once

#include <QPainterPath>
#include <QRegularExpression>
#include <cmath>
#include <numbers>

namespace trace {

// The bundled masters use SVG path commands with comma, whitespace or sign separators.
inline QPainterPath sessionPath(const QString &data)
{
    static const QRegularExpression token(R"([A-Za-z]|[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?)");
    QStringList values;
    auto matches=token.globalMatch(data);
    while (matches.hasNext()) values.append(matches.next().captured());
    int i=0;
    QChar command, last;
    QPointF previousControl;
    QPainterPath path;
    auto arc=[&](double rx,double ry,double rotation,bool large,bool positive,QPointF end) {
        const QPointF start=path.currentPosition();
        if (start==end) return;
        rx=std::abs(rx);ry=std::abs(ry);
        if (rx==0 || ry==0) {path.lineTo(end);return;}
        const double angle=rotation*std::numbers::pi/180;
        const double co=std::cos(angle),si=std::sin(angle);
        const QPointF d=(start-end)/2;
        const double x=co*d.x()+si*d.y(),y=-si*d.x()+co*d.y();
        const double scale=std::hypot(x/rx,y/ry);
        if (scale>1) {rx*=scale;ry*=scale;}
        const double ratio=x*x/(rx*rx)+y*y/(ry*ry);
        const double sign=large==positive?-1:1;
        const double centerScale=sign*std::sqrt(qMax(0.0,(1-ratio)/ratio));
        const double cx=centerScale*rx*y/ry,cy=-centerScale*ry*x/rx;
        const QPointF center=(start+end)/2+QPointF(co*cx-si*cy,si*cx+co*cy);
        const double first=std::atan2((y-cy)/ry,(x-cx)/rx);
        double sweep=std::atan2((-y-cy)/ry,(-x-cx)/rx)-first;
        if (positive && sweep<0) sweep+=2*std::numbers::pi;
        if (!positive && sweep>0) sweep-=2*std::numbers::pi;
        const int count=qMax(1,int(std::ceil(std::abs(sweep)/(std::numbers::pi/2))));
        auto point=[&](double u,double v){return center+QPointF(co*rx*u-si*ry*v,si*rx*u+co*ry*v);};
        for(int j=0;j<count;++j) {
            const double a=first+sweep*j/count,b=first+sweep*(j+1)/count;
            const double k=4./3.*std::tan((b-a)/4);
            path.cubicTo(point(std::cos(a)-k*std::sin(a),std::sin(a)+k*std::cos(a)),
                         point(std::cos(b)+k*std::sin(b),std::sin(b)-k*std::cos(b)),
                         j+1==count?end:point(std::cos(b),std::sin(b)));
        }
    };
    while (i<values.size()) {
        if (values[i].at(0).isLetter()) command=values[i++].at(0);
        const bool rel=command.isLower();
        const auto upper=command.toUpper().toLatin1();
        const QPointF base=rel?path.currentPosition():QPointF{};
        if (upper=='Z') {path.closeSubpath();last=command;command={};continue;}
        const int needed=upper=='H'||upper=='V'?1:upper=='Q'||upper=='S'?4:upper=='C'?6:upper=='A'?7:
                         upper=='M'||upper=='L'||upper=='T'?2:0;
        if (!needed || i+needed>values.size()) return {};
        for (int j=0;j<needed;++j) if (values[i+j].at(0).isLetter()) return {};
        auto num=[&](){return values[i++].toDouble();};
        auto point=[&](){const double x=num(),y=num();return base+QPointF(x,y);};
        if (upper=='M') {path.moveTo(point());command=rel?QChar('l'):QChar('L');}
        if (upper=='L') path.lineTo(point());
        if (upper=='H') path.lineTo(base.x()+num(),path.currentPosition().y());
        if (upper=='V') path.lineTo(path.currentPosition().x(),base.y()+num());
        if (upper=='Q' || upper=='T') {
            const auto p=upper=='Q'?point():last.toUpper()=='Q'||last.toUpper()=='T'?
                         2*path.currentPosition()-previousControl:path.currentPosition();
            path.quadTo(p,point());previousControl=p;
        }
        if (upper=='C' || upper=='S') {
            const auto a=upper=='C'?point():last.toUpper()=='C'||last.toUpper()=='S'?
                         2*path.currentPosition()-previousControl:path.currentPosition();
            const auto b=point(),end=point();
            path.cubicTo(a,b,end);previousControl=b;
        }
        if (upper=='A') {
            const double rx=num(),ry=num(),rotation=num();
            const bool large=num()!=0,positive=num()!=0;
            arc(rx,ry,rotation,large,positive,point());
        }
        last=QChar(upper);
    }
    return path;
}
}
