#include "workspace_style.h"
#include <QtWidgets>
#include <QtSvg/QSvgGenerator>
#include <QPdfWriter>
#include <cmath>
#include "formula.h"
#include "expression.h"
#include "canvas.h"

#include "components/shape.h"

class Editor : public QMainWindow {
    QGraphicsScene scene;
    Canvas *view;
    QListWidget *library;
    QStringList types=componentNames();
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
            painter.setPen(QPen(sample.pen().color(),2.8/factor,sample.pen().style(),Qt::FlatCap,Qt::MiterJoin));painter.setBrush(sample.brush());
            painter.drawPath(sample.path());painter.fillPath(sample.ink,sample.pen().color());painter.end();icon.setDevicePixelRatio(2);
            auto item=new QListWidgetItem(QIcon(icon),type,library);
            item->setToolTip("拖入画布或双击插入"+type);
        }
        auto category=new QComboBox;
        category->addItem("全部学科");category->addItems(componentGroups().keys());
        layout->addWidget(search);layout->addWidget(category);layout->addWidget(library);dock->setWidget(panel);addDockWidget(Qt::LeftDockWidgetArea,dock);
        auto filter=[this,category,search]{
            auto visibleTypes=componentGroups().value(category->currentText());
            for(int row=0;row<library->count();++row){auto item=library->item(row);
                item->setHidden(!item->text().contains(search->text(),Qt::CaseInsensitive)||
                                (category->currentIndex()>0&&!visibleTypes.contains(item->text())));}
        };
        connect(category,&QComboBox::currentTextChanged,this,filter);
        connect(search,&QLineEdit::textChanged,this,filter);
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
        auto inspector=new QDockWidget("对象参数",this);
        inspector->setMinimumWidth(205);
        addDockWidget(Qt::RightDockWidgetArea,inspector);
        auto refresh=[this,inspector]{
            if(auto old=inspector->widget()){old->hide();old->deleteLater();}
            auto panel=new QWidget;
            inspector->setWidget(panel);
            auto form=new QFormLayout(panel);
            auto selection=scene.selectedItems();
            if(selection.size()!=1){form->addRow(new QLabel(selection.isEmpty()?"未选择对象":"已选择多个对象"));return;}
            auto data=describe(selection.first());auto key=data["id"].toString();
            auto title=new QLabel(data["type"].toString());title->setObjectName("heading");form->addRow(title);
            QMap<QString,QLineEdit*> fields;
            for(auto pair:QList<QPair<QString,QString>>{{"x","X"},{"y","Y"},{"scale","缩放"},{"rotation","旋转 °"},{"size","形状参数"},{"height","高度"},{"cap","椭圆半高"},{"opening","半张角 °"},{"expression","函数"},{"xmin","定义域起点"},{"xmax","定义域终点"},{"color","颜色"},{"font","字体"},{"points","字号"}}){
                auto value=data.value(pair.first);if(!value.isString()&&!value.isDouble())continue;
                auto input=new QLineEdit(value.toVariant().toString());fields[pair.first]=input;form->addRow(pair.second,input);
            }
            auto apply=new QPushButton("应用修改");form->addRow(apply);
            connect(apply,&QPushButton::clicked,panel,[this,fields,key,data]() mutable {
                QJsonObject changes{{"op","update"},{"id",key}};
                for(auto it=fields.begin();it!=fields.end();++it){
                    auto value=it.value()->text();if(value==data[it.key()].toVariant().toString())continue;
                    if(data[it.key()].isDouble()){bool ok;double v=value.toDouble(&ok);if(!ok){it.value()->setFocus();return;}changes[it.key()]=v;}
                    else changes[it.key()]=value;
                }
                auto result=command(changes);if(result["ok"].toBool())data=result["item"].toObject();if(!result["ok"].toBool())statusBar()->showMessage(result["error"].toString(),4000);
            });
        };
        connect(&scene,&QGraphicsScene::selectionChanged,this,refresh);refresh();
        auto prop=inspector->toggleViewAction();prop->setText("参数");bar->addAction(prop);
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
