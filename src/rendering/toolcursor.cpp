#include "toolcursor.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace trace {
QCursor ToolCursor::render() const
{
    const bool hand=shape==Grab || shape==Grabbing;
    const bool cut=shape==Scissors;
    const QPointF tip=cut ? QPointF(3,3) : shape==Text ? QPointF(12,14)
        : (shape==Stretch || shape==Move || shape==Rod || hand) ? QPointF(14,14) : QPointF(3,2);
    // Keep the pivot on an integer logical pixel even at fractional device scales.
    const double scale=size/28.;
    const int pad=cut ? qCeil(size*1.18) : 0;
    const QPoint hotspot=cut ? QPoint(pad,pad) : (tip*scale).toPoint();
    const int pixels=qCeil((cut ? pad*2 : size+4)*dpr);
    QPixmap image(pixels,pixels);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(hotspot);
    p.scale(scale,scale);
    p.save();
    p.rotate(angle);
    p.translate(-tip);
    const bool blocked=badge==Forbidden;
    const bool iris=accent==QColor("#6945DD");
    const QColor ink=blocked ? QColor("#9893AC") : contrast ? QColor(Qt::black)
        : active ? (iris ? QColor("#4922B4") : accent.darker(135))
        : hot ? accent : (iris ? QColor("#2D2546") : accent.darker(115));
    const QColor highlight=contrast ? QColor(Qt::white) : iris ? QColor("#BDAFFF")
        : QColor::fromRgbF(.65+.35*accent.redF(),.65+.35*accent.greenF(),.65+.35*accent.blueF());
    auto stroke=[&](QColor color,double w) {
        p.setPen(QPen(color,w,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    };
    QPainterPath path;
    auto line=[&](double x,double y,double a,double b){path.moveTo(x,y);path.lineTo(a,b);};
    auto arrow=[&]{
        line(3,14,25,14);
        line(3,14,8,9);line(3,14,8,19);
        line(25,14,20,9);line(25,14,20,19);
    };
    switch(shape) {
    case Grab:
    case Grabbing: {
        const bool closed=shape==Grabbing;
        path.moveTo(10,25);
        path.cubicTo(10,22,4,19,3,14);
        path.quadTo(3,11,6,13);
        path.lineTo(9,16);
        const double tops[]={closed?8.:5.,closed?7.:3.,closed?8.:5.,closed?10.:8.};
        for (int i=0;i<4;++i) {
            const double x=9+4*i,y=tops[i];
            path.lineTo(x,y+2);
            path.cubicTo(x,y-.7,x+4,y-.7,x+4,y+2);
            path.lineTo(x+4,closed?14:13);
        }
        path.cubicTo(25,20,21,21,21,25);
        path.closeSubpath();
        break;
    }
    case Text:
        path.moveTo(7,3);path.quadTo(12,3,12,6);path.quadTo(12,3,17,3);
        line(12,6,12,22);path.moveTo(7,25);path.quadTo(12,25,12,22);path.quadTo(12,22,17,25);
        line(6,14,9,14);line(15,14,18,14);break;
    case Scissors:
        line(16,19,3,3);
        if (active) { line(10,19,12,14);line(12,14,5,4); }
        else line(10,19,20,6);
        path.addEllipse(QPointF(7.5,21.5),3.5,3.5);
        path.addEllipse(QPointF(18.5,21.5),3.5,3.5);break;
    case Move:
        line(3,14,25,14);line(14,3,14,25);
        for(int i=0;i<4;++i){
            QTransform t;t.translate(14,14);t.rotate(i*90);
            path.moveTo(t.map(QPointF(-3,-8)));path.lineTo(t.map(QPointF(0,-11)));path.lineTo(t.map(QPointF(3,-8)));
        }break;
    case Stretch: arrow();break;
    case Rod: line(4,14,21,14);path.addEllipse(QPointF(4,14),2,2);path.addEllipse(QPointF(23,14),3,3);break;
    default:
        path.moveTo(3,2);path.lineTo(24,11);path.lineTo(14,14);path.lineTo(10,24);path.closeSubpath();
    }
    stroke(Qt::white,contrast?6:4.7);p.drawPath(path);
    stroke(ink,contrast?2.7:2.1);
    if(hand) p.setBrush(shape==Grabbing ? highlight : QColor(Qt::white));
    if(shape==Pointer || shape==Node || shape==Edge || shape==Tangent)
        p.setBrush(fine ? QColor(Qt::white) : ink);
    p.drawPath(path);
    if(shape==Grabbing){
        stroke(ink,1.65);
        p.drawLine(QPointF(9,16),QPointF(16,16));
        p.drawArc(QRectF(12,16,6,6),0,90*16);
    }
    if(shape==Pointer && !fine){stroke(highlight,1.5);p.drawLine(QPointF(7,6),QPointF(16,10));}
    if(cut){stroke(Qt::white,1);p.setBrush(accent);p.drawEllipse(QPointF(12,14),2.2,2.2);}
    p.restore();
    p.translate(-tip);
    if(badge!=None || active || shape==Node || shape==Edge || shape==Tangent){
        p.translate(22,22);
        const QColor fill=blocked ? QColor("#CF415C") : accent;
        stroke(Qt::white,1.6);p.setBrush(fill);
        if(badge!=None){
            p.drawEllipse(QPointF(),5.4,5.4);
            if(blocked) p.drawLine(-3,-3,3,3);
            else if(badge==Snap) p.drawRect(QRectF(-2,-2,4,4));
            else if(badge==Constraint){p.drawLine(-2,-3,-2,2);p.drawLine(-2,2,3,2);}
            else {p.drawLine(-3,0,3,0);if(badge==Add)p.drawLine(0,-3,0,3);}
        } else if(shape==Node)p.drawRect(QRectF(-3,-3,6,6));
        else if(shape==Edge){stroke(Qt::white,4);p.drawLine(-3,2,3,-2);stroke(fill,2);p.drawLine(-3,2,3,-2);}
        else p.drawEllipse(QPointF(),3.3,3.3);
    }
    p.end();
    return QCursor(image,hotspot.x(),hotspot.y());
}
}
