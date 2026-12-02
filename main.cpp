#include "workspace_style.h"
#include <QtWidgets>
#include <QtSvg/QSvgGenerator>
#include <QPdfWriter>
#include <cmath>
#include "formula.h"
#include "expression.h"
#include "canvas.h"

class Shape : public QGraphicsPathItem {
public:
    QVariant itemChange(GraphicsItemChange change,const QVariant &value)override{
        if(change==ItemPositionChange && scene() && isSelected() && !data(1).toString().isEmpty() && QApplication::mouseButtons().testFlag(Qt::LeftButton)){
            auto delta=value.toPointF()-pos();for(auto peer:scene()->items())if(peer!=this&&!peer->isSelected()&&peer->data(1)==data(1))peer->moveBy(delta.x(),delta.y());}
        return QGraphicsPathItem::itemChange(change,value);}
    QString kind;
    double size = 1;
    QPolygonF nodes;
    QPointF startAnchor{.5,.5},endAnchor{.5,.5};
    QString startId,endId,expression="sin(x)";
    double xmin=-5,xmax=5,opening=32,height=100,cap=12;
    bool adjusting=false;int activeNode=-1;
    explicit Shape(QString type) : kind(type) {
        setFlags(ItemIsSelectable | ItemIsMovable | ItemIsFocusable | ItemSendsGeometryChanges);
        setPen(QPen(QColor("#23454b"), 1.7));
        rebuild();
    }
    void rebuild() {
        QPainterPath p;
        const double w = size * 80;
        if(kind=="函数曲线"){
            bool joined=false;double prev=0;for(int k=0;k<=480;++k){double x=xmin+(xmax-xmin)*k/480,y=Expression(expression,x).value();if(!std::isfinite(y)||std::abs(y)>50){joined=false;continue;}QPointF pt(x*24,-y*24);if(joined&&std::abs(y-prev)<8)p.lineTo(pt);else p.moveTo(pt);prev=y;joined=true;}
        }else if(kind=="点"||kind=="交点"){p.addEllipse(QPointF(),3,3);
        }else if(kind=="坐标轴"){p.moveTo(-100,0);p.lineTo(100,0);p.lineTo(94,-3);p.moveTo(0,65);p.lineTo(0,-65);p.lineTo(-3,-59);
        }else if(kind=="弯箭"){p.moveTo(0,0);p.cubicTo(5,-32,w-5,-32,w,0);p.lineTo(w-5,-6);p.moveTo(w,0);p.lineTo(w+3,-8);
        }else if(kind=="双键"){p.moveTo(0,-3);p.lineTo(w,-3);p.moveTo(0,3);p.lineTo(w,3);
        }else if(kind=="三键"){for(int j=-1;j<=1;++j){p.moveTo(0,j*5);p.lineTo(w,j*5);}
        }else if(kind=="试管"){p.moveTo(-10,-40);p.lineTo(-10,25);p.arcTo(-10,15,20,20,180,180);p.lineTo(10,-40);
        }else if(kind=="支架"){p.moveTo(-22,40);p.lineTo(22,40);p.moveTo(-12,40);p.lineTo(-12,-50);p.moveTo(-12,-20);p.lineTo(30,-20);
        }else if(kind=="通量箭头"||kind=="光线"){
            if(nodes.size()<2)nodes={QPointF(0,0),QPointF(w,0)};p.addPolygon(nodes);auto tip=nodes.last(),d=tip-nodes[nodes.size()-2];double len=std::hypot(d.x(),d.y());
            if(len>0){d/=len;QPointF side(-d.y(),d.x());p.moveTo(tip-d*9+side*4);p.lineTo(tip);p.lineTo(tip-d*9-side*4);}
        }else if(kind=="路径" || kind=="引线"||kind=="垂线"){
            if(nodes.isEmpty())nodes << QPointF(0,0) << QPointF(60,0);
            p.addPolygon(nodes);
        } else if(kind=="截面"){p.addEllipse(0,0,w,24);
        } else if(kind=="烧瓶"){p.moveTo(-8,-40);p.lineTo(-8,-10);p.cubicTo(-45,28,-32,42,0,42);p.cubicTo(32,42,45,28,8,-10);p.lineTo(8,-40);
        } else if(kind=="冷凝管"){p.addRect(-35,-9,70,18);p.moveTo(-48,0);p.lineTo(48,0);p.moveTo(-22,-9);p.lineTo(-30,-22);p.moveTo(22,9);p.lineTo(30,22);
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
            p.moveTo(0,0); p.lineTo(10,0);
            for(int i=0;i<12;++i) p.lineTo(10+(i+1)*w/14,(i%2?1:-1)*8);
            p.lineTo(w+12,0);
        } else {
            p.moveTo(0,0); p.lineTo(w,0); p.moveTo(w-10,-5); p.lineTo(w,0); p.lineTo(w-10,5);
        }
        setPath(p);
        setBrush(kind=="圆柱" || kind=="环形微元" || kind=="透镜" ? QBrush(QColor("#dcebea")) : Qt::NoBrush);
    }
    QPolygonF handles()const{
        if(kind=="圆柱")return {QPointF(80*size,height),QPointF(40*size,2*cap)};
        if(kind=="环形微元"){double a=opening*3.141592653589793/180,r=80+18*size;return {QPointF(r,0),QPointF(r*std::cos(a),-r*std::sin(a))};}
        return nodes;
    }
    void paint(QPainter *p,const QStyleOptionGraphicsItem *opt,QWidget *w)override{
        QGraphicsPathItem::paint(p,opt,w);if(adjusting&&isSelected()){p->setBrush(Qt::white);p->setPen(QColor("#007e81"));for(auto pt:handles())p->drawEllipse(pt,3,3);}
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
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *e)override{if(activeNode>=0){if(!nodes.isEmpty()&&(kind=="引线"||kind=="通量箭头"||kind=="光线")&&(activeNode==0||activeNode==nodes.size()-1)){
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

class Editor : public QMainWindow {
    QGraphicsScene scene;
    Canvas *view;
    QListWidget *library;
    QStringList types={"圆柱","环形微元","通量箭头","透镜","弹簧","引线","路径","截面","烧瓶","冷凝管","苯环","滑轮","斜面","坐标轴","点","交点","垂线","函数曲线","光线","弯箭","双键","三键","试管","支架"};
public:
    Editor() {
        setWindowTitle("SciSketch"); resize(1100,750);
        view=new Canvas(&scene);view->boards=&boards;view->setAcceptDrops(true);view->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        view->insert=[this](QString k,QPointF p){command({{"op","add"},{"type",k},{"x",p.x()},{"y",p.y()}});}; view->setRenderHint(QPainter::Antialiasing);
        view->setDragMode(QGraphicsView::RubberBandDrag); setCentralWidget(view);
        auto dock=new QDockWidget("组件",this); auto panel=new QWidget;
        dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
        dock->setTitleBarWidget(new QWidget(dock));
        panel->setObjectName("catalog");
        panel->setMinimumWidth(218);
        auto layout=new QVBoxLayout(panel);
        layout->setContentsMargins(12,12,8,10);
        layout->setSpacing(10);
        auto heading=new QLabel("组件库");
        heading->setObjectName("heading");
        layout->addWidget(heading); auto search=new QLineEdit;
        search->setPlaceholderText("搜索组件"); library=new ComponentList;library->setDragEnabled(true); library->setViewMode(QListView::IconMode);
        library->setMovement(QListView::Static);
        library->setResizeMode(QListView::Adjust);
        library->setIconSize(QSize(74,42));
        library->setGridSize(QSize(90,76));
        library->setSpacing(3);
        search->setClearButtonEnabled(true);
        for(const auto &type:types){
            Shape sample(type);
            QPixmap icon(148,84);icon.fill(Qt::transparent);
            QPainter painter(&icon);painter.setRenderHint(QPainter::Antialiasing);
            auto bounds=sample.path().boundingRect();
            double factor=qMin(116/qMax(1.,bounds.width()),60/qMax(1.,bounds.height()));
            painter.translate(74,42);painter.scale(factor,factor);painter.translate(-bounds.center());
            painter.setPen(QPen(QColor("#395577"),2.8/factor));painter.setBrush(sample.brush());
            painter.drawPath(sample.path());painter.end();icon.setDevicePixelRatio(2);
            auto item=new QListWidgetItem(QIcon(icon),type,library);
            item->setToolTip("拖入画布或双击插入"+type);
        }
        layout->addWidget(search);layout->addWidget(library);dock->setWidget(panel);addDockWidget(Qt::LeftDockWidgetArea,dock);
        connect(search,&QLineEdit::textChanged,this,[this](QString s){for(int i=0;i<library->count();++i) library->item(i)->setHidden(!library->item(i)->text().contains(s));});
        connect(library,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem *i){view->insert(i->text(),view->mapToScene(view->viewport()->rect().center()));});
        auto bar=addToolBar("编辑");
        bar->setMovable(false);
        auto brand=new QLabel("SciSketch");brand->setObjectName("brand");bar->addWidget(brand);
        bar->addSeparator();
        auto action=[&](QString label,QString hint,auto fn){auto a=bar->addAction(label);a->setToolTip(hint);connect(a,&QAction::triggered,this,fn);return a;};
        action("打开","打开工程",[this]{load();})->setShortcut(QKeySequence::Open);
        action("保存","保存可编辑工程",[this]{save();})->setShortcut(QKeySequence::Save);
        bar->addSeparator();
        action("文字","点击画布输入文字",[this]{tool="text";});
        action("公式","点击画布输入 LaTeX",[this]{tool="formula";});
        startControl();
        bar->addSeparator();
        action("＋","放大画布",[this]{view->scale(1.2,1.2);});
        action("－","缩小画布",[this]{view->scale(1/1.2,1/1.2);});
        action("删除","删除选中对象",[this]{for(auto i:scene.selectedItems())erase(i);})->setShortcut(QKeySequence::Delete);
        auto prop=bar->addAction("属性");prop->setToolTip("编辑选中对象的尺寸、角度、颜色和字体");
        connect(prop,&QAction::triggered,this,[this]{auto sel=scene.selectedItems();if(sel.isEmpty())return;auto i=sel.first();auto original=describe(i);
            QDialog dialog(this);dialog.setWindowTitle("对象属性");QFormLayout layout(&dialog);QMap<QString,QLineEdit*> fields;
            for(auto pair:QList<QPair<QString,QString>>{{"x","X"},{"y","Y"},{"scale","缩放"},{"rotation","角度"},{"size","形状参数"},{"color","颜色"},{"font","字体"},{"points","字号"}}){
                auto value=original.value(pair.first);if(!value.isString()&&!value.isDouble())continue;auto field=new QLineEdit(value.toVariant().toString());fields[pair.first]=field;layout.addRow(pair.second,field);}
            QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout.addRow(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            if(dialog.exec()==QDialog::Accepted){QJsonObject q{{"op","update"},{"id",id(i)}};for(auto it=fields.begin();it!=fields.end();++it){auto value=it.value()->text();q[it.key()]=original[it.key()].isDouble()?QJsonValue(value.toDouble()):QJsonValue(value);}command(q);}});
        auto menu=menuBar()->addMenu("编辑");
        auto boardAction=menu->addAction("新建画板");connect(boardAction,&QAction::triggered,this,[this]{bool ok;double w=QInputDialog::getDouble(this,"新建画板","宽度 (mm)",100,1,3000,1,&ok);if(!ok)return;double h=QInputDialog::getDouble(this,"新建画板","高度 (mm)",70,1,3000,1,&ok);if(!ok)return;auto pt=view->mapToScene(view->viewport()->rect().center());command({{"op","artboard"},{"name",QString("画板 %1").arg(boards.size()+1)},{"rect",QJsonArray{pt.x(),pt.y(),w*96/25.4,h*96/25.4}}});});
        auto edit=[this,menu](QString title,QString op,QKeySequence key={}){auto a=menu->addAction(title);a->setShortcut(key);connect(a,&QAction::triggered,this,[this,op]{QJsonObject q{{"op",op}};
            if(op=="library.store"||op=="library.insert"){auto lib=readJson(dataDir()+"/components.json");auto name=op=="library.store"?QInputDialog::getText(this,"个人组件","名称"):QInputDialog::getItem(this,"个人组件","名称",lib.keys(),0,false);if(name.isEmpty())return;q["name"]=name;}
            auto r=command(q);if(!r["ok"].toBool())statusBar()->showMessage(r["error"].toString(),3000);});};
        edit("撤销","undo",QKeySequence::Undo);edit("重做","redo",QKeySequence::Redo);edit("复制","copy",QKeySequence::Copy);edit("粘贴","paste",QKeySequence::Paste);
        edit("组合","group");edit("取消组合","ungroup");edit("水平居中对齐","align");edit("水平等距分布","distribute");
        edit("存为个人组件","library.store");edit("插入个人组件","library.insert");edit("恢复草稿","recover");
        auto space=new QWidget;space->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        bar->addWidget(space);
        auto exportAction=action("导出","导出当前图形为 SVG、PDF、PNG 或 JPG",[this]{output();});
        bar->widgetForAction(exportAction)->setObjectName("primary");
        prop->setEnabled(false);
        connect(&scene,&QGraphicsScene::selectionChanged,this,[this,prop]{prop->setEnabled(!scene.selectedItems().isEmpty());});
        setStyleSheet(QString::fromUtf8(workspaceStyle));
    }
    QGraphicsTextItem *addText(QString value){
        auto t=scene.addText(value); t->setFlags(QGraphicsItem::ItemIsMovable|QGraphicsItem::ItemIsSelectable|QGraphicsItem::ItemIsFocusable);
        t->setTextInteractionFlags(Qt::TextEditorInteraction);return t;
    }
    #include "control.inc"
    void save(QString path={}){
        QString f=!path.isEmpty()?path:QFileDialog::getSaveFileName(this,"保存",{},"SciSketch (*.sci)");if(f.isEmpty())return;
        QJsonArray arr;
        for(auto i:scene.items(Qt::AscendingOrder)){
            arr.append(describe(i));
        }
        QSaveFile file(f);auto bytes=QJsonDocument(QJsonObject{{"version",1},{"items",arr},{"artboards",boards}}).toJson();
        if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())report(path,"保存失败",file.errorString());
    }
    void load(QString path={}){
        QString f=!path.isEmpty()?path:QFileDialog::getOpenFileName(this,"打开",{},"SciSketch (*.sci)");if(f.isEmpty())return;
        QFile file(f);if(!file.open(QIODevice::ReadOnly)){report(path,"打开失败",file.errorString());return;}
        auto doc=QJsonDocument::fromJson(file.readAll()).object();auto arr=doc["items"].toArray();
        bool valid=doc["version"].toInt()==1 && doc["items"].isArray();
        for(auto v:arr){auto o=v.toObject();auto k=o["type"].toString();valid &= o["x"].isDouble() && o["y"].isDouble() && ((k=="text"||k=="formula")?o["text"].isString():types.contains(k)&&o["size"].toDouble()>=0.1&&o["size"].toDouble()<=9);}
        if(!valid){report(path,"打开失败","工程格式无效");return;}
        if(path.isEmpty() && !scene.items().isEmpty() && QMessageBox::question(this,"打开工程","替换当前画布？")!=QMessageBox::Yes)return;
        restore(doc);view->fitInView(scene.itemsBoundingRect().adjusted(-20,-20,20,20),Qt::KeepAspectRatio);
    }
    void report(QString path,QString title,QString message){failure=message;if(path.isEmpty())QMessageBox::warning(this,title,message);}
    void output(QString path={},QJsonObject options={}){
        if(scene.items().isEmpty()){report(path,"导出失败","画布为空");return;}
        auto f=!path.isEmpty()?path:QFileDialog::getSaveFileName(this,"导出",{},"SVG (*.svg);;PDF (*.pdf);;PNG (*.png);;JPG (*.jpg)");if(f.isEmpty())return;
        if(path.isEmpty()){QStringList scopes{"全部内容"};if(!scene.selectedItems().isEmpty())scopes<<"选区";for(int j=0;j<boards.size();++j)scopes<<QString("画板 %1 · ").arg(j+1)+boards[j].toObject()["name"].toString();
            if(scopes.size()>1){bool picked;auto scope=QInputDialog::getItem(this,"导出范围","范围",scopes,0,false,&picked);if(!picked)return;if(scope=="选区")options["scope"]="selection";else if(scope!="全部内容"){options["scope"]="artboard";options["index"]=scopes.indexOf(scope)-(scopes.contains("选区")?2:1);}}}
        QString ext=QFileInfo(f).suffix().toLower();if(!QStringList{"png","jpg","jpeg","svg","pdf"}.contains(ext)){report(path,"导出失败","未知导出格式");return;}
        QElapsedTimer timer;timer.start();
        while(true){bool pending=false;for(auto i:scene.items())if(auto eq=dynamic_cast<Formula*>(i);eq&&!eq->source.isEmpty()&&(eq->renderedSource!=eq->source||!eq->renderError.isEmpty())){
            if(!eq->renderError.isEmpty()||timer.elapsed()>5000){report(path,"导出失败","公式尚未完成或无法渲染");return;}pending=true;}
            if(!pending)break;QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents,10);QThread::msleep(1);}
        QRectF bounds=scene.itemsBoundingRect().adjusted(-6,-6,6,6);
        if(options["scope"]=="selection"){bounds={};for(auto i:scene.selectedItems())bounds|=i->sceneBoundingRect();if(bounds.isEmpty()){report(path,"导出失败","选区为空");return;}}
        if(options["scope"]=="artboard"){int n=options.value("index").toInt();if(n<0||n>=boards.size()){report(path,"导出失败","找不到画板");return;}auto r=boards[n].toObject()["rect"].toArray();bounds=QRectF(r[0].toDouble(),r[1].toDouble(),r[2].toDouble(),r[3].toDouble());}
        auto size=bounds.size().toSize().expandedTo(QSize(1,1));auto selected=scene.selectedItems();scene.clearSelection();scene.clearFocus();auto restoreSelection=qScopeGuard([&]{for(auto i:selected)i->setSelected(true);});
        QSaveFile file(f);if(!file.open(QIODevice::WriteOnly)){report(path,"导出失败",file.errorString());return;}
        auto draw=[&](QPaintDevice *dev){QPainter p(dev);if(!p.isActive())return false;p.setRenderHint(QPainter::Antialiasing);scene.render(&p,QRectF(QPointF(),size),bounds);return p.end();};
        bool ok=false;
        if(f.endsWith(".svg",Qt::CaseInsensitive)){QSvgGenerator g;g.setOutputDevice(&file);g.setSize(size);g.setViewBox(QRect(QPoint(),size));g.setResolution(96);ok=draw(&g);}
        else if(f.endsWith(".pdf",Qt::CaseInsensitive)){QPdfWriter g(&file);g.setResolution(96);g.setPageSize(QPageSize(QSizeF(size)*25.4/96,QPageSize::Millimeter));g.setPageMargins(QMarginsF());ok=draw(&g);}
        else{bool png=f.endsWith(".png",Qt::CaseInsensitive);double dpi=options.value("dpi").toDouble(96);if(dpi<12||dpi>2400){report(path,"导出失败","DPI 超出范围");return;}size*=dpi/96;if(qint64(size.width())*size.height()>64000000){report(path,"导出失败","图像尺寸过大");return;}
        QImage img(size,QImage::Format_ARGB32_Premultiplied);img.setDotsPerMeterX(qRound(dpi/0.0254));img.setDotsPerMeterY(img.dotsPerMeterX());
        QColor bg(options["background"].toString(png?"transparent":"white"));img.fill(bg);ok=draw(&img)&&img.save(&file,png?"PNG":"JPG",png?-1:options.value("quality").toInt(94));}
        if(!ok||!file.commit())report(path,"导出失败",file.errorString());
    }
};
int main(int argc,char **argv){QApplication app(argc,argv);app.setStyle("Fusion");Editor w;w.show();return app.exec();}
