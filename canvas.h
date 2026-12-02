#pragma once
#include <QtWidgets>
class ComponentList : public QListWidget {
    void startDrag(Qt::DropActions) override {
        if(!currentItem())return;
        QDrag drag(this);auto mime=new QMimeData;
        mime->setData("application/x-scisketch-component",currentItem()->text().toUtf8());
        drag.setMimeData(mime);drag.exec(Qt::CopyAction);
    }
};
class Canvas : public QGraphicsView {
public:
    using QGraphicsView::QGraphicsView;
    QJsonArray *boards=nullptr;
    std::function<void(QString,QPointF)> insert;
protected:
    void dragEnterEvent(QDragEnterEvent *e)override{if(e->mimeData()->hasFormat("application/x-scisketch-component"))e->acceptProposedAction();else QGraphicsView::dragEnterEvent(e);}
    void dragMoveEvent(QDragMoveEvent *e)override{if(e->mimeData()->hasFormat("application/x-scisketch-component"))e->acceptProposedAction();else QGraphicsView::dragMoveEvent(e);}
    void dropEvent(QDropEvent *e)override{if(e->mimeData()->hasFormat("application/x-scisketch-component")){insert(QString::fromUtf8(e->mimeData()->data("application/x-scisketch-component")),mapToScene(e->position().toPoint()));e->acceptProposedAction();}else QGraphicsView::dropEvent(e);}
    void drawBackground(QPainter *p,const QRectF &area)override{
        p->fillRect(area,boards&&!boards->isEmpty()?QColor("#edf1f2"):Qt::white);
        if(boards)for(auto v:*boards){auto o=v.toObject();auto r=o["rect"].toArray();if(r.size()!=4)continue;
        QRectF b(r[0].toDouble(),r[1].toDouble(),r[2].toDouble(),r[3].toDouble());p->fillRect(b,Qt::white);p->setPen(QColor("#a6b7b8"));p->drawRect(b);p->drawText(b.topLeft()-QPointF(0,4),o["name"].toString());}
    }
    void wheelEvent(QWheelEvent *e)override{if(e->modifiers()&Qt::ControlModifier){double f=std::pow(1.2,e->angleDelta().y()/120.);scale(f,f);e->accept();}else QGraphicsView::wheelEvent(e);}
};
