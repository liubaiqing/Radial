    QJsonArray boards;
    QVector<QJsonObject> history;
    int cursor=-1;
    bool restoring=false;
    QTimer commitTimer;
    QJsonObject snapshot(){
        QJsonArray items;for(auto item:scene.items(Qt::AscendingOrder)){auto entry=describe(item);entry.remove("selected");items.append(entry);}
        return {{"version",1},{"items",items},{"artboards",boards}};
    }
    QString dataDir(){
        auto custom=qEnvironmentVariable("SCISKETCH_DATA_DIR");if(!custom.isEmpty()){QDir().mkpath(custom);return custom;}auto p=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);QDir().mkpath(p);return p;
    }
    bool writeJson(QString path,QJsonObject value){
        QSaveFile file(path);auto data=QJsonDocument(value).toJson(QJsonDocument::Compact);
        return file.open(QIODevice::WriteOnly)&&file.write(data)==data.size()&&file.commit();
    }
    QJsonObject readJson(QString path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(f.readAll()).object();}
    void remember(){
        if(restoring || QApplication::mouseButtons()!=Qt::NoButton)return;
        auto now=snapshot();if(cursor>=0 && history[cursor]==now)return;
        history.resize(cursor+1);history.append(now);if(history.size()>80)history.removeFirst();cursor=history.size()-1;
        writeJson(dataDir()+"/draft.json",now);
    }
    void restore(QJsonObject state){
        restoring=true;editing.clear();code->hide();index.clear();scene.clear();boards=state["artboards"].toArray();
        for(auto v:state["items"].toArray())create(v.toObject());restoring=false;
    }
    void historyStep(int delta){remember();int next=cursor+delta;if(next>=0&&next<history.size()){restore(history[next]);cursor=next;writeJson(dataDir()+"/draft.json",history[next]);}}
    QJsonObject extra(QJsonObject q){
        auto err=[](QString s){return QJsonObject{{"ok",false},{"error",s}};};
        QJsonObject reply{{"ok",true}};auto op=q["op"].toString();
        QList<QGraphicsItem*> items;
        if(q.contains("ids")){for(auto v:q["ids"].toArray()){auto item=lookup(v.toString());if(!item)return err("unknown id");if(!items.contains(item))items.append(item);}}
        else items=scene.selectedItems();
        if(op=="undo"||op=="redo"){historyStep(op=="undo"?-1:1);return reply;}
        if(op=="artboard"){if(q.contains("rect")){auto rect=q["rect"].toArray();if(rect.size()!=4||rect[2].toDouble()<=0||rect[3].toDouble()<=0)return err("invalid rect");boards.append(QJsonObject{{"name",q["name"]},{"rect",rect}});view->viewport()->update();}reply["artboards"]=boards;}
        else if(op=="group"||op=="ungroup"||op=="layer"){
            if(items.isEmpty())return err("select objects or provide ids");QString group=op=="group"?QUuid::createUuid().toString():QString();
            for(auto i:items){if(op=="layer")i->setZValue(q["z"].toDouble());else i->setData(1,group);}reply["group"]=group;
        }else if(op=="align"||op=="distribute"){
            if(items.size()<2)return err("select at least two objects");bool vertical=q["axis"]=="y";
            auto coord=[vertical](QGraphicsItem *i){auto p=i->sceneBoundingRect().center();return vertical?p.y():p.x();};
            std::sort(items.begin(),items.end(),[&](auto a,auto b){return coord(a)<coord(b);});
            double first=coord(items.first()),step=(coord(items.last())-first)/(items.size()-1);
            for(int j=0;j<items.size();++j){double d=first+(op=="distribute"?j*step:0)-coord(items[j]);items[j]->moveBy(vertical?0:d,vertical?d:0);}
        }else if(op.startsWith("library.")||op=="copy"||op=="paste"){
            auto path=dataDir()+"/components.json";auto lib=readJson(path);auto name=q["name"].toString();
            if(op=="library.list"){reply["names"]=QJsonArray::fromStringList(lib.keys());return reply;}
            if(op=="library.store"||op=="copy"){if(items.isEmpty())return err("empty selection");QJsonArray ar;for(auto i:items)ar.append(describe(i));
                if(op=="copy")QApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(ar).toJson(QJsonDocument::Compact)));
                else{if(name.isEmpty())return err("name required");lib[name]=ar;if(!writeJson(path,lib))return err("cannot write library");}}
            else if(op=="library.insert"||op=="paste"){
                auto ar=op=="paste"?QJsonDocument::fromJson(QApplication::clipboard()->text().toUtf8()).array():lib[name].toArray();
                if(ar.isEmpty())return err("no components");
                QHash<QString,QString> ids;for(auto v:ar){auto o=v.toObject();if(!types.contains(o["type"].toString())&&o["type"]!="text"&&o["type"]!="formula")return err("invalid component");ids[o["id"].toString()]=QUuid::createUuid().toString();}
                scene.clearSelection();QJsonArray inserted;
                for(auto v:ar){auto o=v.toObject();o["id"]=ids[o["id"].toString()];o["group"]="";for(auto k:{"startId","endId"})o[k]=ids.value(o[k].toString());
                    o["x"]=o["x"].toDouble()+q.value("dx").toDouble(12);o["y"]=o["y"].toDouble()+q.value("dy").toDouble(12);auto i=create(o);i->setSelected(true);inserted.append(id(i));}reply["ids"]=inserted;
            }else return err("unknown operation");
        }else return err("unknown operation");
        remember();return reply;
    }
    void closeEvent(QCloseEvent *ev) override {remember();QMainWindow::closeEvent(ev);}
