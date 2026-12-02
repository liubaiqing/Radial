#pragma once
#include "catalog.h"
#include "../expression.h"
class Shape : public QGraphicsPathItem {
public:
    QVariant itemChange(GraphicsItemChange change,const QVariant &value)override{
        if(change==ItemPositionChange && scene() && isSelected() && !data(1).toString().isEmpty() && QApplication::mouseButtons().testFlag(Qt::LeftButton)){
            auto delta=value.toPointF()-pos();for(auto peer:scene()->items())if(peer!=this&&!peer->isSelected()&&peer->data(1)==data(1))peer->moveBy(delta.x(),delta.y());}
        return QGraphicsPathItem::itemChange(change,value);}
    QPainterPath ink;
    void tip(QPainterPath &outline,QPointF end,QPointF direction,double length=11){
        double norm=std::hypot(direction.x(),direction.y());if(norm<.00001)return;
        QPointF unit=direction/norm,side(-unit.y(),unit.x());
        static const QPainterPath master=[]{
            QPainterPath path,fill;
            readTextbookPath(textbookMasters()["单向箭头"].toObject()["parts"].toArray(),1,path,fill);
            return fill;
        }();
        auto box=master.boundingRect();
        QTransform transform;
        transform.translate(end.x(),end.y());
        transform.rotateRadians(std::atan2(direction.y(),direction.x()));
        transform.scale(length/box.width(),length/box.width());
        transform.translate(-box.right(),-box.center().y());
        auto head=transform.map(master);ink.addPath(head);outline.addPath(head);
    }
    QString kind;
    double size = 1;
    QPolygonF nodes;
    QPointF startAnchor{.5,.5},endAnchor{.5,.5};
    QString startId,endId,expression="sin(x)";
    double xmin=-5,xmax=5,opening=32,height=100,cap=12;
    bool adjusting=false;int activeNode=-1;
    explicit Shape(QString type) : kind(type) {
        setFlags(ItemIsSelectable | ItemIsMovable | ItemIsFocusable | ItemSendsGeometryChanges);
        setPen(QPen(QColor("#191919"), 1.55,kind=="虚线"?Qt::DashLine:Qt::SolidLine,Qt::FlatCap,Qt::MiterJoin));
        rebuild();
    }
    void rebuild() {
        QPainterPath p;
        const double w = size * 80;
        ink=QPainterPath();
        bool arrow=kind=="通量箭头"||kind=="光线"||kind=="单向箭头"||kind=="双向箭头";
        bool polyline=kind=="路径"||kind=="引线"||kind=="垂线";
        if((arrow||polyline)&&nodes.size()<2)nodes={QPointF(),QPointF(arrow?w:60,0)};
        bool modifiedNodes=(arrow||polyline)&&nodes!=QPolygonF{QPointF(),QPointF(arrow?80:60,0)};
        if(modifiedNodes){
            p.addPolygon(nodes);
            if(arrow){
                auto d=nodes.last()-nodes[nodes.size()-2];
                tip(p,nodes.last(),d,qMin(7.,std::hypot(d.x(),d.y())*.36));
                d=nodes.first()-nodes[1];
                if(kind=="双向箭头")tip(p,nodes.first(),d,qMin(7.,std::hypot(d.x(),d.y())*.36));
            }
        }else if(kind=="函数曲线"&&(expression!="sin(x)"||xmin!=-5||xmax!=5)){
            bool joined=false;double prev=0;
            for(int k=0;k<=480;++k){
                double x=xmin+(xmax-xmin)*k/480,y=Expression(expression,x).value();
                if(!std::isfinite(y)||std::abs(y)>50){joined=false;continue;}
                QPointF pt(x*24,-y*24);
                if(joined&&std::abs(y-prev)<8)p.lineTo(pt);else p.moveTo(pt);
                prev=y;joined=true;
            }
        }else if(kind=="环形微元"&&(opening!=32||size!=1)){
            double r=80+18*size;
            p.arcMoveTo(-r,-r,2*r,2*r,-opening);p.arcTo(-r,-r,2*r,2*r,-opening,2*opening);
            p.arcTo(-80,-80,160,160,opening,-2*opening);p.closeSubpath();
        }else{
            readTextbookPath(textbookMasters()[kind].toObject()["parts"].toArray(),
                             kind=="圆柱"||arrow||polyline?1:size,p,ink);
            if(kind=="圆柱"&&(height!=100||cap!=12||size!=1)){
                for(int i=0;i<p.elementCount();++i){
                    auto e=p.elementAt(i);
                    double y=e.y<50?e.y*cap/12:height+(e.y-100)*cap/12;
                    p.setElementPositionAt(i,e.x*size,y);
                }
            }
        }
        setPath(p);
        setBrush(Qt::NoBrush);
    }
    QPolygonF handles()const{
        if(kind=="圆柱")return {QPointF(80*size,height),QPointF(40*size,2*cap)};
        if(kind=="环形微元"){double a=opening*3.141592653589793/180,r=80+18*size;return {QPointF(r,0),QPointF(r*std::cos(a),-r*std::sin(a))};}
        return nodes;
    }
    void paint(QPainter *p,const QStyleOptionGraphicsItem *opt,QWidget *w)override{
        QGraphicsPathItem::paint(p,opt,w);p->fillPath(ink,pen().color());if(adjusting&&isSelected()){p->setBrush(Qt::white);p->setPen(QColor("#6851AF"));for(auto pt:handles())p->drawEllipse(pt,3,3);}
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e)override{
        if(adjusting){auto pts=handles();for(int j=0;j<pts.size();++j)if(QLineF(e->pos(),pts[j]).length()<9){activeNode=j;e->accept();return;}}
        QGraphicsPathItem::mousePressEvent(e);
    }
    void mouseMoveEvent(QGraphicsSceneMouseEvent *e)override{
        if(activeNode<0){QGraphicsPathItem::mouseMoveEvent(e);return;}auto v=e->pos();
        if(kind=="圆柱"){if(activeNode==0){size=qBound(.1,v.x()/80,9.);height=qBound(12.,v.y(),800.);}else cap=qBound(1.,v.y()/2,100.);}
        else if(kind=="环形微元"){if(activeNode==0)size=qBound(.1,(v.x()-80)/18,9.);else opening=qBound(3.,std::abs(std::atan2(v.y(),v.x())*180/3.141592653589793),175.);}
        else {nodes[activeNode]=v;if(activeNode==0)startId.clear();if(activeNode==nodes.size()-1)endId.clear();}rebuild();e->accept();
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *e)override{if(activeNode>=0){if(!nodes.isEmpty()&&(kind=="引线"||kind=="通量箭头"||kind=="光线"||kind=="单向箭头"||kind=="双向箭头")&&(activeNode==0||activeNode==nodes.size()-1)){
            auto pt=mapToScene(nodes[activeNode]);auto nearby=scene()->items(QRectF(pt-QPointF(8,8),QSizeF(16,16)),Qt::IntersectsItemBoundingRect);
            for(auto it:nearby){auto shape=dynamic_cast<Shape*>(it);if(!shape||shape==this||!shape->nodes.isEmpty())continue;
                auto local=shape->mapFromScene(pt);auto b=shape->boundingRect();if(b.isEmpty())continue;QPointF anchor(qBound(0.,(local.x()-b.left())/b.width(),1.),qBound(0.,(local.y()-b.top())/b.height(),1.));
                if(activeNode==0){startId=it->data(0).toString();startAnchor=anchor;}else{endId=it->data(0).toString();endAnchor=anchor;}break;}}
            activeNode=-1;e->accept();return;}QGraphicsPathItem::mouseReleaseEvent(e);}
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *e) override {
        if(kind=="函数曲线"){bool ok;auto v=QInputDialog::getText(nullptr,kind,"y(x) =",QLineEdit::Normal,expression,&ok);if(ok){expression=v;rebuild();}e->accept();return;}
        if(!nodes.isEmpty()||kind=="圆柱"||kind=="环形微元"){adjusting=!adjusting;update();e->accept();return;}
        bool ok;
        double v=QInputDialog::getDouble(nullptr,kind,"形状参数",size,0.1,9,2,&ok);
        if(ok){size=v;rebuild();} e->accept();
    }
};


