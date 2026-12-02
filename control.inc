    #include "workflow.inc"
    bool batching=false;
    QLocalServer server;
    QProcess math;
    QPlainTextEdit *code=nullptr;
    QString editing, tool, failure;
    QHash<QString,QGraphicsItem*> index;
    void erase(QGraphicsItem *item){auto key=id(item);index.remove(key);if(editing==key){editing.clear();code->hide();}delete item;}
    QString id(QGraphicsItem *item){
        if(item->data(0).toString().isEmpty())item->setData(0,QUuid::createUuid().toString(QUuid::WithoutBraces));
        auto key=item->data(0).toString();index.insert(key,item);return key;
    }
    QGraphicsItem *lookup(QString key){return index.value(key,nullptr);}
    void render(Formula *f){
        f->renderError.clear();
        if(math.state()==QProcess::NotRunning){f->renderError="公式服务不可用";return;}
        QJsonObject req{{"id",id(f)},{"text",f->source},{"color",f->color.name()}};
        math.write(QJsonDocument(req).toJson(QJsonDocument::Compact)+"\n");
    }
    void updateLinks(){
        for(auto i:scene.items()){auto line=dynamic_cast<Shape*>(i);
            if(!line)continue;
            if(line->kind=="交点"||line->kind=="垂线"){auto a=lookup(line->startId),b=lookup(line->endId);auto ray=[](QGraphicsItem *i){auto s=dynamic_cast<Shape*>(i);return s&&s->nodes.size()>=2?QLineF(s->mapToScene(s->nodes.first()),s->mapToScene(s->nodes.last())):QLineF();};
                QLineF rb=ray(b);if(!a||rb.isNull())continue;
                if(line->kind=="交点"){QPointF pt;QLineF ra=ray(a);if(!ra.isNull()&&ra.intersects(rb,&pt)!=QLineF::NoIntersection&&pt!=line->pos())line->setPos(pt);}
                else{auto pt=a->scenePos(),d=rb.p2()-rb.p1();auto foot=rb.p1()+d*(QPointF::dotProduct(pt-rb.p1(),d)/QPointF::dotProduct(d,d));QPolygonF pts{line->mapFromScene(pt),line->mapFromScene(foot)};if(pts!=line->nodes){line->nodes=pts;line->rebuild();}}continue;}
            if((line->kind!="引线"&&line->kind!="通量箭头"&&line->kind!="光线"&&line->kind!="单向箭头"&&line->kind!="双向箭头")||line->nodes.size()<2)continue;
            auto pts=line->nodes;auto anchor=[&](QString key,QPointF a,QPointF &point){if(auto owner=lookup(key)){auto b=owner->boundingRect();point=line->mapFromScene(owner->mapToScene(b.topLeft()+QPointF(a.x()*b.width(),a.y()*b.height())));}};
            anchor(line->startId,line->startAnchor,pts.first());anchor(line->endId,line->endAnchor,pts.last());
            if(pts!=line->nodes){line->nodes=pts;line->rebuild();}
        }
    }
    void startControl(){
        connect(&scene,&QGraphicsScene::changed,this,[this]{updateLinks();});
        code=new QPlainTextEdit(view->viewport());code->resize(270,78);code->hide();code->setPlaceholderText("LaTeX");
        connect(code,&QPlainTextEdit::textChanged,this,[this]{if(auto f=dynamic_cast<Formula*>(lookup(editing))){f->source=code->toPlainText();render(f);}});
        view->viewport()->installEventFilter(this);
        history.append(snapshot());cursor=0;
        commitTimer.setSingleShot(true);commitTimer.setInterval(450);
        connect(&commitTimer,&QTimer::timeout,this,[this]{remember();});
        connect(&scene,&QGraphicsScene::changed,this,[this]{if(!restoring)commitTimer.start();});
        auto root=QCoreApplication::applicationDirPath();
        QString node=root+"/node.exe";if(!QFileInfo::exists(node))node="node";
        math.start(node,{root+"/formula.cjs"});
        connect(&math,&QProcess::readyReadStandardOutput,this,[this]{
            while(math.canReadLine()){auto msg=QJsonDocument::fromJson(math.readLine()).object();
            if(auto f=dynamic_cast<Formula*>(lookup(msg["id"].toString()));f&&msg["text"]==f->source){
                if(msg.contains("svg")){f->accept(msg["svg"].toString().toUtf8());f->renderedSource=f->source;f->renderError.clear();}
                else f->renderError=msg["error"].toString();}}
        });
        server.setSocketOptions(QLocalServer::UserAccessOption);
        if(!server.listen(qEnvironmentVariable("SCISKETCH_PIPE","SciSketch.Editor")))statusBar()->showMessage("CLI 由另一窗口使用");
        connect(&server,&QLocalServer::newConnection,this,[this]{while(auto s=server.nextPendingConnection()){
            connect(s,&QLocalSocket::disconnected,s,&QObject::deleteLater);
            s->setReadBufferSize(16*1024*1024);
            auto receive=[this,s]{if(!s->canReadLine()){if(s->bytesAvailable()>=16*1024*1024)s->abort();return;}
                auto q=QJsonDocument::fromJson(s->readLine()).object();auto result=command(q);
                s->write(QJsonDocument(result).toJson(QJsonDocument::Compact)+"\n");s->flush();};
            connect(s,&QLocalSocket::readyRead,this,receive);receive();
        }});
    }
    void editFormula(Formula *f){
        editing.clear();code->setPlainText(f->source);editing=id(f);
        QPoint pos=view->mapFromScene(f->sceneBoundingRect().topRight())+QPoint(12,0);
        auto vp=view->viewport();if(pos.x()+code->width()>vp->width())pos.setX(view->mapFromScene(f->sceneBoundingRect().topLeft()).x()-code->width()-12);
        code->move(qBound(0,pos.x(),qMax(0,vp->width()-code->width())),qBound(0,pos.y(),qMax(0,vp->height()-code->height())));
        code->show();code->setFocus();
    }
    bool eventFilter(QObject *obj,QEvent *e)override{
        if(obj==view->viewport()&&(e->type()==QEvent::MouseButtonPress||e->type()==QEvent::MouseButtonDblClick)){
            auto m=static_cast<QMouseEvent*>(e);auto pt=m->position().toPoint();
            if(m->button()!=Qt::LeftButton)return false;
            if(e->type()==QEvent::MouseButtonDblClick){if(auto f=dynamic_cast<Formula*>(view->itemAt(pt))){editFormula(f);return true;}}
            if(e->type()==QEvent::MouseButtonPress){code->hide();editing.clear();
            if(tool=="text"){auto t=addText("");t->setPos(view->mapToScene(pt));t->setFocus();tool.clear();return true;}
            if(tool=="formula"){auto f=new Formula;scene.addItem(f);f->setPos(view->mapToScene(pt));tool.clear();editFormula(f);return true;}}
        }return false;
    }
    QJsonObject describe(QGraphicsItem *i){
        QJsonObject o{{"id",id(i)},{"x",i->x()},{"y",i->y()},{"scale",i->scale()},{"rotation",i->rotation()}};
        o["selected"]=i->isSelected();o["group"]=i->data(1).toString();o["z"]=i->zValue();
        if(auto s=dynamic_cast<Shape*>(i)){o["type"]=s->kind;o["size"]=s->size;if(s->kind=="交点"){o["startId"]=s->startId;o["endId"]=s->endId;}
        if(s->kind=="函数曲线"){o["expression"]=s->expression;o["xmin"]=s->xmin;o["xmax"]=s->xmax;}
        if(s->kind=="圆柱"){o["height"]=s->height;o["cap"]=s->cap;}if(s->kind=="环形微元")o["opening"]=s->opening;if(!s->nodes.isEmpty()){QJsonArray pts;for(auto pt:s->nodes)pts.append(QJsonArray{pt.x(),pt.y()});o["points"]=pts;o["startAnchor"]=QJsonArray{s->startAnchor.x(),s->startAnchor.y()};o["endAnchor"]=QJsonArray{s->endAnchor.x(),s->endAnchor.y()};o["startId"]=s->startId;o["endId"]=s->endId;}o["color"]=s->pen().color().name();}
        else if(auto f=dynamic_cast<Formula*>(i)){o["type"]="formula";o["text"]=f->source;o["color"]=f->color.name();}
        else if(auto t=dynamic_cast<QGraphicsTextItem*>(i)){o["type"]="text";o["text"]=t->toPlainText();o["color"]=t->defaultTextColor().name();o["font"]=t->font().family();o["points"]=t->font().pointSizeF();}
        return o;
    }
    void apply(QGraphicsItem *i,QJsonObject o){
        if(o.contains("group"))i->setData(1,o["group"].toString());i->setZValue(o.value("z").toDouble(i->zValue()));
        i->setPos(o.value("x").toDouble(i->x()),o.value("y").toDouble(i->y()));
        i->setScale(o.value("scale").toDouble(i->scale()));i->setRotation(o.value("rotation").toDouble(i->rotation()));
        QColor c(o["color"].toString());
        if(auto s=dynamic_cast<Shape*>(i)){s->height=o.value("height").toDouble(s->height);s->cap=o.value("cap").toDouble(s->cap);s->opening=o.value("opening").toDouble(s->opening);s->expression=o.value("expression").toString(s->expression);s->xmin=o.value("xmin").toDouble(s->xmin);s->xmax=o.value("xmax").toDouble(s->xmax);
            s->size=o.value("size").toDouble(s->size);if(o.contains("points")){s->nodes.clear();for(auto pt:o["points"].toArray()){auto xy=pt.toArray();if(xy.size()==2)s->nodes<<QPointF(xy[0].toDouble(),xy[1].toDouble());}}
            auto point=[&](QString key,QPointF fallback){auto v=o[key].toArray();return v.size()==2?QPointF(v[0].toDouble(),v[1].toDouble()):fallback;};s->startAnchor=point("startAnchor",s->startAnchor);s->endAnchor=point("endAnchor",s->endAnchor);
            s->startId=o.value("startId").toString(s->startId);s->endId=o.value("endId").toString(s->endId);
            s->rebuild();if(c.isValid()){auto p=s->pen();p.setColor(c);s->setPen(p);}}
        if(auto f=dynamic_cast<Formula*>(i)){if(c.isValid())f->color=c;if(o.contains("text")||c.isValid()){f->source=o.value("text").toString(f->source);render(f);}}
        if(auto t=dynamic_cast<QGraphicsTextItem*>(i)){if(c.isValid())t->setDefaultTextColor(c);if(o.contains("text"))t->setPlainText(o["text"].toString());
            auto font=t->font();if(o.contains("font"))font.setFamily(o["font"].toString());if(o["points"].toDouble()>0)font.setPointSizeF(o["points"].toDouble());t->setFont(font);}
    }
    QGraphicsItem *create(QJsonObject o){
        QString k=o["type"].toString();QGraphicsItem *i=nullptr;
        if(k=="text")i=addText("");else if(k=="formula"){i=new Formula;scene.addItem(i);}
        else if(types.contains(k)){i=new Shape(k);scene.addItem(i);}
        if(i){i->setData(0,o["id"].toString());id(i);apply(i,o);}return i;
    }
    QJsonObject command(QJsonObject q){
        auto err=[](QString s){return QJsonObject{{"ok",false},{"error",s}};};
        QJsonObject reply{{"ok",true}};QString op=q["op"].toString();auto i=lookup(q["id"].toString());
        if(op=="batch"){
            auto ops=q["commands"].toArray();if(ops.isEmpty()||ops.size()>10000)return err("expected 1..10000 edit commands");
            auto before=snapshot();batching=true;QJsonArray results;
            for(auto entry:ops){auto sub=entry.toObject();auto name=sub["op"].toString();if(!QStringList{"add","update","remove","select"}.contains(name)){restore(before);batching=false;return err("unsupported batch operation");}
                auto r=command(sub);if(!r["ok"].toBool()){restore(before);batching=false;r["index"]=results.size();return r;}results.append(r);}
            batching=false;updateLinks();remember();reply["results"]=results;return reply;}
        if(op=="help"){reply["protocol"]=1;QJsonObject categories;for(auto it=componentGroups().cbegin();it!=componentGroups().cend();++it)categories[it.key()]=QJsonArray::fromStringList(it.value());reply["categories"]=categories;reply["operations"]="new batch list get add update select remove view pan fit zoom open save export undo redo group ungroup layer align distribute artboard copy paste library.list library.store library.insert recover";reply["types"]=QJsonArray::fromStringList(types+QStringList{"text","formula"});reply["fields"]="id type x y size scale rotation color text font points path factor expression xmin xmax height cap opening z group startId endId startAnchor endAnchor";
            reply["exportOptions"]="scope=all|selection|artboard, index, dpi, background, quality";
            reply["batch"]="commands: array of add/update/remove/select; atomic";
            reply["library"]="library.store {name,ids}, library.insert {name,dx,dy}, library.list";
            reply["geometry"]="交点: startId/endId reference two paths; 垂线: startId references a point, endId a path";}
        else if(op=="list"){updateLinks();QJsonArray a;for(auto item:scene.items(Qt::AscendingOrder)){auto o=describe(item);if(auto f=dynamic_cast<Formula*>(item))o["preview"]=f->renderError.isEmpty()?(f->renderedSource==f->source?"ready":"pending"):"invalid";a.append(o);}reply["items"]=a;}
        else if(op=="add"||op=="update"){
            if(q.contains("size")&&(q["size"].toDouble()<0.1||q["size"].toDouble()>9))return err("size outside 0.1..9");
            if(q.contains("scale")&&q["scale"].toDouble()<=0)return err("invalid scale");
            for(auto k:{"x","y","size","scale","rotation","z","xmin","xmax","opening","height","cap"})if(q.contains(k)&&(!q[k].isDouble()||std::abs(q[k].toDouble())>1000000))return err(QString("invalid numeric field: ")+k);
            if(q.contains("color")&&!QColor(q["color"].toString()).isValid())return err("invalid color");
            if(q.contains("points")&&q["points"].isArray()){for(auto v:q["points"].toArray()){auto a=v.toArray();if(a.size()!=2||!a[0].isDouble()||!a[1].isDouble())return err("invalid path point");}}
            if(op=="add"){if(i)return err("duplicate id");i=create(q);}else if(i){auto old=i->pos();apply(i,q);auto delta=i->pos()-old;auto group=i->data(1).toString();if(!delta.isNull()&&!group.isEmpty())for(auto peer:scene.items())if(peer!=i&&peer->data(1).toString()==group)peer->moveBy(delta.x(),delta.y());}
            if(!i)return err("unknown type or id");reply["item"]=describe(i);}
        else if(op=="remove"||op=="select"){if(!i)return err("unknown id");if(op=="remove")erase(i);else{if(!q["extend"].toBool())scene.clearSelection();i->setSelected(true);}}
        else if(op=="view"){auto pt=view->mapToScene(view->viewport()->rect().center());reply["x"]=pt.x();reply["y"]=pt.y();reply["zoom"]=view->transform().m11();}
        else if(op=="pan"){view->centerOn(q["x"].toDouble(),q["y"].toDouble());}
        else if(op=="fit"){view->fitInView(scene.itemsBoundingRect().adjusted(-12,-12,12,12),Qt::KeepAspectRatio);}
        else if(op=="new"){restore({});remember();}
        else if(op=="get"){if(!i)return err("unknown id");reply["item"]=describe(i);}
        else if(op=="zoom"){double factor=q["factor"].toDouble();if(factor<=0||factor>100)return err("invalid factor");view->scale(factor,factor);}
        else if(op=="open"||op=="save"||op=="export"){updateLinks();auto path=q["path"].toString();if(!QDir::isAbsolutePath(path))return err("absolute path required");
            failure.clear();if(op=="open")load(path);else if(op=="save")save(path);else output(path,q);if(!failure.isEmpty())return err(failure);}
        else if(op=="recover"){auto state=readJson(dataDir()+"/draft.json");if(!state.contains("items"))return err("no draft");restore(state);}
        else return extra(q);
        if(!batching&&(op=="add"||op=="update"||op=="remove"||op=="open"))remember();return reply;
    }

