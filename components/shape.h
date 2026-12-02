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
        QPainterPath head;head.moveTo(end);head.lineTo(end-unit*length+side*(length*.39));
        head.lineTo(end-unit*(length*.74));head.lineTo(end-unit*length-side*(length*.39));head.closeSubpath();
        ink.addPath(head);outline.addPath(head);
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
        if(textbookMasters().contains(kind)){
            readTextbookPath(textbookMasters()[kind].toObject()["parts"].toArray(),size,p,ink);
        }else if(kind=="虚线"){p.moveTo(0,0);p.lineTo(w,0);}
        else if(circuitMasters().contains(kind)){
            for(const auto &line:circuitMasters()[kind].toArray()){
                bool first=true;
                for(const auto &point:line.toArray()){
                    auto xy=point.toArray();QPointF pt(xy[0].toDouble()*size,xy[1].toDouble());
                    if(first)p.moveTo(pt);else p.lineTo(pt);first=false;
                }
            }
        }else if(kind=="矩形"){p.addRect(0,0,w,50);}
        else if(kind=="椭圆"){p.addEllipse(0,0,w,50);}
        else if(kind=="直角标记"){p.moveTo(0,-w/4);p.lineTo(w/4,-w/4);p.lineTo(w/4,0);}
        else if(kind=="角弧"){p.arcMoveTo(-w/2,-w/2,w,w,0);p.arcTo(-w/2,-w/2,w,w,0,45);}
        else if(kind=="单键"){p.moveTo(0,0);p.lineTo(w,0);}
        else if(kind=="尺寸线"){p.moveTo(0,-7);p.lineTo(0,7);p.moveTo(w,-7);p.lineTo(w,7);p.moveTo(0,0);p.lineTo(w,0);tip(p,{0,0},{-1,0},8);tip(p,{w,0},{1,0},8);}
        else if(kind=="凹透镜"){p.moveTo(-w/5,-45);p.lineTo(w/5,-45);p.quadTo(0,0,w/5,45);p.lineTo(-w/5,45);p.quadTo(0,0,-w/5,-45);p.closeSubpath();}
        else if(kind=="平面镜"){p.moveTo(0,0);p.lineTo(w,0);for(double x=0;x<w;x+=8){p.moveTo(x,0);p.lineTo(x+5,6);}}
        else if(kind=="锥形瓶"){p.moveTo(-7,-38);p.lineTo(-7,-15);p.lineTo(-w/2,38);p.quadTo(-w/2,42,-w/2+5,42);p.lineTo(w/2-5,42);p.quadTo(w/2,42,w/2,38);p.lineTo(7,-15);p.lineTo(7,-38);}
        else if(kind=="烧杯"){p.moveTo(-w/2-5,-32);p.lineTo(-w/2,-28);p.lineTo(-w/2,35);p.quadTo(-w/2,40,-w/2+5,40);p.lineTo(w/2-5,40);p.quadTo(w/2,40,w/2,35);p.lineTo(w/2,-32);for(int y=-16;y<30;y+=12){p.moveTo(w/2,y);p.lineTo(w/2-8,y);}}
        else if(kind=="函数曲线"){
            bool joined=false;double prev=0;for(int k=0;k<=480;++k){double x=xmin+(xmax-xmin)*k/480,y=Expression(expression,x).value();if(!std::isfinite(y)||std::abs(y)>50){joined=false;continue;}QPointF pt(x*24,-y*24);if(joined&&std::abs(y-prev)<8)p.lineTo(pt);else p.moveTo(pt);prev=y;joined=true;}
        }else if(kind=="点"||kind=="交点"){p.addEllipse(QPointF(),3,3);
        }else if(kind=="坐标轴"||kind=="三维坐标轴"){
            auto axis=[&](QPointF start,QPointF end){p.moveTo(start);p.lineTo(end);tip(p,end,end-start);};
            axis({-100,0},{100,0});axis({0,65},{0,-65});if(kind=="三维坐标轴")axis({0,0},{-48,38});
        }else if(kind=="弯箭"){p.moveTo(0,0);p.cubicTo(5,-32,w-5,-32,w,0);tip(p,{w,0},{5,32});
        }else if(kind=="双键"){p.moveTo(0,-3);p.lineTo(w,-3);p.moveTo(0,3);p.lineTo(w,3);
        }else if(kind=="三键"){for(int j=-1;j<=1;++j){p.moveTo(0,j*5);p.lineTo(w,j*5);}
        }else if(kind=="试管"){p.moveTo(-10,-40);p.lineTo(-10,25);p.arcTo(-10,15,20,20,180,180);p.lineTo(10,-40);
        }else if(kind=="支架"){p.moveTo(-22,40);p.lineTo(22,40);p.moveTo(-12,40);p.lineTo(-12,-50);p.moveTo(-12,-20);p.lineTo(30,-20);
        }else if(kind=="通量箭头"||kind=="光线"||kind=="单向箭头"||kind=="双向箭头"){
            if(nodes.size()<2)nodes={QPointF(0,0),QPointF(w,0)};p.addPolygon(nodes);auto tip=nodes.last(),d=tip-nodes[nodes.size()-2];double len=std::hypot(d.x(),d.y());
            if(len>0){this->tip(p,tip,d,qMin(11.,len*.36));if(kind=="双向箭头")this->tip(p,nodes.first(),nodes.first()-nodes[1],qMin(11.,QLineF(nodes.first(),nodes[1]).length()*.36));}
        }else if(kind=="路径" || kind=="引线"||kind=="垂线"){
            if(nodes.isEmpty())nodes << QPointF(0,0) << QPointF(60,0);
            p.addPolygon(nodes);
        } else if(kind=="截面"){p.addEllipse(0,0,w,24);
        } else if(kind=="烧瓶"){p.moveTo(-8,-40);p.lineTo(-8,-10);p.cubicTo(-45,28,-32,42,0,42);p.cubicTo(32,42,45,28,8,-10);p.lineTo(8,-40);
        } else if(kind=="冷凝管"){p.addRect(-35,-9,70,18);for(double y:{-3.,3.}){p.moveTo(-48,y);p.lineTo(48,y);}p.moveTo(-22,-9);p.lineTo(-30,-22);p.moveTo(22,9);p.lineTo(30,22);
        } else if(kind=="苯环"){for(int j=0;j<=6;++j){double a=j*3.141592653589793/3;QPointF v(w/2*std::cos(a),w/2*std::sin(a));if(j==0)p.moveTo(v);else p.lineTo(v);}p.addEllipse(QPointF(),w/4,w/4);
        } else if(kind=="滑轮"){p.addEllipse(QPointF(),w/2,w/2);p.addEllipse(QPointF(),4,4);
        } else if(kind=="斜面"){p.moveTo(0,0);p.lineTo(w,0);p.lineTo(w,-45);p.closeSubpath();
        } else if (kind == "圆柱") {
            p.moveTo(0,cap); p.arcTo(0,0,w,2*cap,180,-180);
            p.lineTo(w,height); p.arcTo(0,height-cap,w,2*cap,0,-180); p.closeSubpath();
            p.addEllipse(0,0,w,2*cap);
        } else if (kind == "环形微元") {
            double r = 80 + 18 * size;
            p.arcMoveTo(-r,-r,2*r,2*r,-opening); p.arcTo(-r,-r,2*r,2*r,-opening,2*opening);
            p.arcTo(-80,-80,160,160,opening,-2*opening); p.closeSubpath();
        } else if (kind == "透镜") {
            p.moveTo(0,-55); p.quadTo(w/2,0,0,55); p.quadTo(-w/2,0,0,-55);
        } else if (kind == "弹簧") {
            p.moveTo(0,0); p.lineTo(8,0);
            for(int i=0;i<7;++i){double x=8+i*w/7; p.cubicTo(x+w/14,-17,x+w/7+3,-14,x+w/7,0);p.cubicTo(x+w/7-4,10,x+w/7-6,7,x+w/7,0);}
            p.lineTo(w+12,0);
        } else {
            p.moveTo(0,0); p.lineTo(w,0); p.moveTo(w-10,-5); p.lineTo(w,0); p.lineTo(w-10,5);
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


