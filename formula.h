#include <QtNetwork>
#include <QtSvg/QSvgRenderer>
class Formula : public QGraphicsItem {
public:
    QString source,renderedSource,renderError;
    QColor color=Qt::black;
    QSvgRenderer renderer;
    QRectF box{0,0,20,24};
    Formula(){setFlags(ItemIsMovable|ItemIsSelectable);}
    QRectF boundingRect()const override{return box;}
    void accept(const QByteArray &svg){
        if(!renderer.load(svg))return;
        auto vb=renderer.viewBoxF(); if(vb.isEmpty())return;
        prepareGeometryChange();box=QRectF(QPointF(),vb.size()*0.021);update();
    }
    void paint(QPainter *p,const QStyleOptionGraphicsItem *,QWidget *)override {
        if(renderer.isValid())renderer.render(p,box);
        if(isSelected()){p->setPen(QPen(Qt::darkCyan,0,Qt::DashLine));p->drawRect(box);}
    }
};
