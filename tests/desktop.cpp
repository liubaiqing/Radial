#include "services/export.h"
#include <cmath>
#include <QStyleHints>
#include "tools/selectiondrag.h"
#include <QQmlEngine>
#include <QQmlExpression>
#include <QFont>
#include <QQmlComponent>
#include <QQmlContext>
#include "rendering/artwork.h"
#include <QTemporaryDir>
#include <QLocalSocket>
#include <QUuid>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QQuickItem>
#include <QFontDatabase>
#include <QFileInfo>
#include <QRegularExpression>
#include <QImage>
#include <QtMath>
#include <QPainter>
#include <QTimer>
#include <QDir>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QDebug>
#include <QFile>
#include <QEventLoop>
#include "core/pathjoin.h"
#include "core/pathedit.h"
#include "geometry/array.h"
#include "services/library.h"
#include "geometry/boolean.h"
#include <QKeyEvent>
#include <QMetaObject>
#include <QVariant>

#include "cli/server.h"
#include "qmlapi/backend.h"
#include "rkeyfilter.h"
#include "qmlapi/boarditem.h"

int runDesktopTests(QGuiApplication &app,QObject *root,trace::Backend &backend,const QTemporaryDir &scratch,const QString &selfTestPath)
{

    QEventLoop ready;
    QTimer::singleShot(150, &ready, &QEventLoop::quit);
    ready.exec();
    QMetaObject::invokeMethod(root, "startSelfTest");
    QVariantList results = root->property("selfTestResults").toList();

    // 真实按键通路：经应用级事件过滤器注入 R 长按
    auto *press = new QKeyEvent(QEvent::KeyPress, Qt::Key_R, Qt::NoModifier, QStringLiteral("r"));
    QCoreApplication::postEvent(&app, press);
    QEventLoop loop;
    QTimer::singleShot(420, &loop, &QEventLoop::quit);
    loop.exec();
    const bool opened = root->property("ringOpenedProbe").toBool();
    // Move through the actual window overlay while R is held, then verify the executed tool.
    auto *testWindow = qobject_cast<QQuickWindow*>(root);
    const QPointF north = root->property("ringCenterProbe").toPointF() + QPointF(0,-110);
    QMouseEvent move(QEvent::MouseMove,north,testWindow->mapToGlobal(north.toPoint()),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QCoreApplication::sendEvent(testWindow,&move);
    QCoreApplication::processEvents();
    QKeyEvent up(QEvent::KeyRelease, Qt::Key_R, Qt::NoModifier, QStringLiteral("r"));
    QCoreApplication::sendEvent(&app, &up);
    results.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("R 键长按经事件过滤器开环")},
                               {QStringLiteral("ok"), opened},
                               {QStringLiteral("detail"), QStringLiteral("POST 模拟按键")}});
    QMetaObject::invokeMethod(root, "cancelRingProbe");
    auto key = [&](int code, Qt::KeyboardModifiers mods) {
        QKeyEvent e(QEvent::KeyPress,code,mods);
        QCoreApplication::sendEvent(root,&e);
    };
    auto check = [&](QString name,bool ok) { results.append(QVariantMap{{"name",name},{"ok",ok},{"detail",QString()}}); };
    #include "boolean_checks.inc"
    #include "pathjoin_checks.inc"
    #include "join_checks.inc"
    #include "array_checks.inc"
    {
        trace::Item path;
        path.id="follower";
        path.points={{10,20},{110,20}};
        auto legacy=path.toJson();
        legacy["constraintSource"]="source";
        legacy["constraints"]=QJsonArray{"equalLength"};
        const auto restored=trace::Item::fromJson(legacy);
        check("旧工程保留路径几何并移除联动数据", restored.points==path.points &&
              !restored.toJson().contains("constraintSource") && !restored.toJson().contains("constraints"));
    }
    #include "library_checks.inc"
    #include "pathedit_checks.inc"
    {
        // A separate engine with no Main, BoardItem or window attached.
        QQmlEngine isolated;
        trace::Backend model;
        trace::RKeyFilter keys;
        isolated.rootContext()->setContextProperty("editor",&model);
        isolated.rootContext()->setContextProperty("rkey",&keys);
        QQmlComponent settings(&isolated);
        settings.loadFromModule("Trace","WorkspaceSettings");
        QScopedPointer<QObject> prefs(settings.create());
        QQmlComponent component(&isolated);
        component.loadFromModule("Trace","WorkspaceController");
        QScopedPointer<QObject> workspace(component.createWithInitialProperties(
            {{"prefsRef",QVariant::fromValue(prefs.data())},{"viewportWidth",800},{"viewportHeight",600}}));
        auto dispatch=[&](const QVariantMap &input) {
            QVariant result;
            if (workspace) QMetaObject::invokeMethod(workspace.data(),"dispatch",Q_RETURN_ARG(QVariant,result),
                                                     Q_ARG(QVariant,QVariant(input)));
            return result.toMap();
        };
        const auto view=dispatch({{"op","view"},{"action","set"},{"zoom",125},{"panX",33}});
        const auto origin=view.value("origin").toList();
        check("独立工作区无窗口平移缩放",view.value("ok").toBool() && origin.size()==2 &&
              origin.first().toDouble()==433 && view.value("zoom").toDouble()==125);
        check("独立工作区无窗口选择工具和读取偏好",
              dispatch({{"op","tool"},{"action","set"},{"name","cubic"}}).value("name")=="cubic" &&
              dispatch({{"op","settings"}}).value("ok").toBool() &&
              dispatch({{"op","shortcuts"}}).value("ok").toBool());
    }
    {
        trace::Document document;
        trace::Item first, second;
        first.id="first"; second.id="second";
        document.add(first); document.add(second);
        document.setSelection({"first"});
        document.resetHistory();
        const auto before=document.state();
        const QVector<trace::Item> originals{document.items.first()};
        const trace::SelectionDrag drag{originals,{}, {},-1,0,0,false};
        drag.apply(document,{33,22},false,false);
        const auto after=document.state();
        document.pushDragState(originals);
        check("独立拖动历史与完整快照一致",before!=after && document.undo() &&
              document.state()==before && document.redo() && document.state()==after);
    }
    {
        trace::Document history;
        history.add(trace::Item{});
        history.resetHistory();
        const auto initial=history.state();
        const auto id=history.add(trace::Item{}).id;
        history.setSelection({id});
        const auto complete=history.state();
        history.pushAppendState(id);
        check("追加历史与完整快照一致",history.undo() && history.state()==initial &&
              history.redo() && history.state()==complete);
        const trace::PathSession arc{"arc",QPolygonF{{0,0},{4,0}},{}};
        const auto validArc=arc.advanced({8,4},{8,4},false,1);
        check("独立圆弧会话拒绝共线点并保留锚点",!arc.advanced({8,0},{8,0},false,1)
              && arc.anchors.size()==2 && validArc && validArc->geometry().has_value());
        const trace::CutGesture shortCut{{0,0},{1,0},1}, longCut{{0,0},{9,0},1};
        check("切割预览与命令共用阈值和间距",shortCut.command().isEmpty() &&
              longCut.valid() && longCut.command().value("gap").toDouble()==longCut.gap());
    }
    check("指向上方并松 R 使用选择",root->property("currentTool").toString()=="select");
    {
        trace::Document shapes;
        trace::Item rect;
        rect.kind=trace::Kind::Rect;
        rect.id="box";rect.pos={0,0};rect.w=rect.h=100;
        rect.fill=Qt::yellow;rect.stroke=Qt::blue;rect.width=3;
        {
            auto sample=rect;
            sample.width=20;
            sample.pos={20,20};
            auto corner=[&]() {
                QImage image(150,150,QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                trace::ArtworkRenderer::paintItem(&painter,sample);
                painter.end();
                return image.pixelColor(11,11);
            };
            check("默认矩形角为直角",corner()==Qt::blue);
            sample.ensureEdges();
            sample.lineStyle["cap"]="round";
            check("圆头矩形角为圆角",corner().alpha()==0);
            sample.lineStyle["cap"]="butt";
            check("平头矩形角恢复直角无缺口",corner()==Qt::blue);
        }
        auto renderStroke=[](const trace::Item &item) {
            QImage image(200,200,QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            trace::ArtworkRenderer::paintItem(&painter,item);
            painter.end();
            return image;
        };
        for (const auto &name:trace::Item::mathShapes()) {
            auto sample=trace::Item::mathShape(name,7);
            sample.pos={35,35};
            sample.width=14;
            const auto original=renderStroke(sample);
            const bool editable=sample.ensureEdges();
            sample.lineStyle["cap"]="butt";
            const auto flat=renderStroke(sample);
            sample.lineStyle["cap"]="round";
            const auto round=renderStroke(sample);
            sample.lineStyle["cap"]="square";
            check("数学图形转角 "+name,editable && original==flat && flat==renderStroke(sample) &&
                  (sample.kind==trace::Kind::Ellipse || flat!=round));
        }
        trace::Item poly;
        poly.points={{20,80},{20,20},{90,20}};
        poly.stroke=Qt::blue;
        poly.width=20;
        check("开放折线使用直角和平头",renderStroke(poly).pixelColor(11,11)==Qt::blue &&
              renderStroke(poly).pixelColor(20,84).alpha()==0);
        poly.ensureEdges();
        poly.edges.last().style["stroke"]="#ff0000";
        const auto split=renderStroke(poly);
        check("分段描边独立保留",split.pixelColor(20,50)==Qt::blue && split.pixelColor(50,20)==Qt::red);
        trace::Document triangle;
        auto acute=trace::Item::mathShape(trace::Item::mathShapes()[4]);
        acute.id="triangle";
        acute.width=30;
        triangle.items={acute};
        triangle.setSelection({acute.id});
        for (const QString scope:{"selection","content","crop"}) {
            const auto output=scratch.filePath(scope+"-join.png");
            const bool written=trace::writeArtwork(triangle,"",output,scope,96,true,{0,0,50,50});
            const QImage image(output);
            check("粗描边三角形导出 "+scope,written && (scope=="crop" ? image.size()==QSize(50,50)
                  : image.height()>=136 && image.pixelColor(image.width()/2,2).alpha()>0));
        }
        shapes.items={rect};
        shapes.setSelection({"box"});
        auto raster=[&](bool bordered) {
            const auto pieces=shapes.cutPreview({50,0},{50,100},6,bordered);
            QImage image(110,110,QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            for (const auto &pair:pieces) {
                trace::ArtworkRenderer::paintItem(&painter,pair.first);
                trace::ArtworkRenderer::paintItem(&painter,pair.second);
            }
            painter.end();
            return image;
        };
        const auto with=raster(true),without=raster(false);
        check("含边切割两侧补足原描边且保留间隙",with.pixelColor(45,50)==Qt::blue &&
              with.pixelColor(54,50)==Qt::blue && with.pixelColor(50,50).alpha()==0 && with.pixelColor(40,50)==Qt::yellow);
        check("无边切割保留原填充",without.pixelColor(45,50)==Qt::yellow && without.pixelColor(54,50)==Qt::yellow);
        auto &shape=shapes.items[0];
        shape.kind=trace::Kind::Ellipse;
        const auto disc=raster(true);
        check("圆形切口补边",disc.pixelColor(45,50)==Qt::blue);
        shape.kind=trace::Kind::Path;
        shape.fill=Qt::transparent;
        shape.points={{0,0},{100,0},{100,100},{0,100},{0,70},{70,70},{70,30},{0,30},{0,0}};
        const auto concave=raster(true);
        check("凹多边形只连接内部区段",concave.pixelColor(45,15)==Qt::blue && concave.pixelColor(45,50).alpha()==0 &&
              concave.pixelColor(45,85)==Qt::blue);
        shape.points={{0,0},{100,20},{0,100}};
        const auto open=raster(true);
        check("开放折线不产生虚构封边",open.pixelColor(45,40).alpha()==0);
    }
    key(Qt::Key_1,Qt::ControlModifier);
    key(Qt::Key_Equal,Qt::ControlModifier);
    check("Ctrl zoom",root->property("zoomPercent").toDouble()==125);
    auto mouse = [&](QEvent::Type type,QPointF p,Qt::MouseButton button=Qt::LeftButton,
                     Qt::KeyboardModifiers modifiers=Qt::NoModifier) {
        QMouseEvent e(type,p,p,type==QEvent::MouseMove?Qt::NoButton:button,
                      type==QEvent::MouseButtonRelease?Qt::NoButton:button,modifiers);
        static ulong timestamp = 1000;
        e.setTimestamp(timestamp += 25);
        QCoreApplication::sendEvent(root,&e);
        QCoreApplication::processEvents();
    };
    auto drag = [&](Qt::MouseButton button,QPointF start=QPointF(600,450),QPointF end=QPointF(700,520)) {
        mouse(QEvent::MouseButtonPress,start,button);
        if (start!=end) mouse(QEvent::MouseMove,end,button);
        mouse(QEvent::MouseButtonRelease,end,button);
    };
    drag(Qt::MiddleButton);
    check("Middle pan", root->property("panX").toDouble()==100);
    key(Qt::Key_0,Qt::ControlModifier);
    check("Fit recenters", root->property("panX").toDouble()==0);
    key(Qt::Key_Space,Qt::NoModifier);
    drag(Qt::LeftButton);
    check("Space pan",root->property("panX").toDouble()==100 && backend.itemCount()==0);
    QKeyEvent spaceUp(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier);
    QCoreApplication::sendEvent(root,&spaceUp);
    key(Qt::Key_0,Qt::ControlModifier);
    key(Qt::Key_M,Qt::NoModifier);
    drag(Qt::LeftButton);
    check("Draw rectangle",backend.itemCount()==1);
    key(Qt::Key_A,Qt::ControlModifier);
    key(Qt::Key_V,Qt::NoModifier);
    if (backend.itemCount()==1) {
        auto *modeBoard=root->findChild<trace::BoardItem *>("drawingViewport");
        drag(Qt::LeftButton,QPointF(650,450),QPointF(650,450));
        check("启动默认为通用粗调，点边选中整个图形",
              modeBoard && !modeBoard->fineTune() && backend.hasSelection() && backend.partInfo().isEmpty());
        key(Qt::Key_Tab,Qt::NoModifier);
        check("Tab 切换至分段微调模式",modeBoard && modeBoard->fineTune());
        drag(Qt::LeftButton,QPointF(650,450),QPointF(650,450));
        check("单击边可直接选取",backend.partInfo().contains("style"));
        drag(Qt::LeftButton,QPointF(600,450),QPointF(600,450));
        check("单击节点可直接选取",backend.partInfo().value("node",-1).toInt()>=0);
        drag(Qt::LeftButton,QPointF(650,480),QPointF(650,480));
        check("单击图形内部可选取整个对象",backend.hasSelection() && backend.partInfo().isEmpty());
        auto nodesAfterInput=[&] {
            auto geometry=backend.document().items.first();
            geometry.ensureEdges();
            return geometry.nodes;
        };
        const auto original=nodesAfterInput();
        mouse(QEvent::MouseButtonPress,{700,520});
        const int corner=backend.selectedPart().node;
        mouse(QEvent::MouseMove,{724,544});
        const auto preview1=nodesAfterInput();
        mouse(QEvent::MouseMove,{750,560});
        const auto preview2=nodesAfterInput();
        bool othersFixed=corner>=0 && original.size()==4 && preview2.size()==4;
        for (int i=0;i<original.size() && othersFixed;++i)
            if (i!=corner && original.at(i)!=preview2.at(i)) othersFixed=false;
        check("鼠标按住时四边形顶点实时移动",corner>=0 && preview1!=original && preview2!=preview1);
        check("拖动四边形一角时其余三角固定",othersFixed);
        mouse(QEvent::MouseButtonRelease,{750,560});
        check("顶点松手后保持预览位置",nodesAfterInput()==preview2);
        backend.undo();
        check("多帧顶点变化可一步撤销",nodesAfterInput()==original);
    }
    key(Qt::Key_A,Qt::ControlModifier);
    key(Qt::Key_Delete,Qt::NoModifier);
    root->setProperty("currentTool","line");
    drag(Qt::LeftButton,{600,450},{700,520});
    root->setProperty("currentTool","select");
    if (backend.itemCount()==1) {
        auto endpoints=[&] {
            auto item=backend.document().items.first();
            item.ensureEdges();
            return item.nodes;
        };
        const auto original=endpoints();
        mouse(QEvent::MouseButtonPress,{700,520});
        mouse(QEvent::MouseMove,{760,444});
        const auto live=endpoints();
        check("斜线端点在松手前改变长度和角度",live.size()==2 && live.at(0)==original.at(0) &&
              live.at(1)!=original.at(1) && live.at(1).y()<original.at(1).y());
        mouse(QEvent::MouseButtonRelease,{760,444});
        check("直线端点松手后保留实时位置",endpoints()==live);
        mouse(QEvent::MouseButtonPress,{760,444});
        mouse(QEvent::MouseMove,{790,420});
        key(Qt::Key_Escape,Qt::NoModifier);
        mouse(QEvent::MouseButtonRelease,{790,420});
        check("Esc 取消拖动并还原端点",endpoints()==live);
        const auto direction=live.last()-live.first();
        mouse(QEvent::MouseButtonPress,{760,444});
        mouse(QEvent::MouseMove,{820,492},Qt::LeftButton,Qt::ShiftModifier);
        const auto locked=endpoints();
        const auto change=locked.last()-live.first();
        mouse(QEvent::MouseButtonRelease,{820,492},Qt::LeftButton,Qt::ShiftModifier);
        check("Shift 拉伸斜线只改变长度且固定另一端",locked.first()==live.first() &&
              qAbs(direction.x()*change.y()-direction.y()*change.x())<1e-6 &&
              change.manhattanLength()>direction.manhattanLength() && endpoints()==locked);
        backend.undo();
        check("锁向拉伸可一步撤销",endpoints()==live);
        // Rotate the pointer by 90 degrees before pressing Shift. The
        // projection onto the old axis is zero, but the radius is unchanged.
        mouse(QEvent::MouseButtonPress,{760,444});
        mouse(QEvent::MouseMove,{606,610});
        key(Qt::Key_Shift,Qt::ShiftModifier);
        const auto perpendicular=endpoints();
        mouse(QEvent::MouseButtonRelease,{606,610},Qt::LeftButton,Qt::ShiftModifier);
        QKeyEvent shiftUp(QEvent::KeyRelease,Qt::Key_Shift,Qt::NoModifier);
        QCoreApplication::sendEvent(root,&shiftUp);
        check("垂直拖动后按 Shift 保留线长和原方向",perpendicular==live && endpoints()==live);
        mouse(QEvent::MouseButtonPress,{760,444});
        mouse(QEvent::MouseMove,{600,450},Qt::LeftButton,Qt::ShiftModifier);
        const auto shortest=endpoints();
        check("Shift 拖到固定端时仍能分辨两端",QLineF(shortest.first(),shortest.last()).length()>=
              qMin(10.,QLineF(live.first(),live.last()).length()));
        key(Qt::Key_Escape,Qt::NoModifier);
        mouse(QEvent::MouseButtonRelease,{600,450});
    } else check("绘制直线供拖动测试",false);
    key(Qt::Key_A,Qt::ControlModifier);
    key(Qt::Key_Delete,Qt::NoModifier);
    check("Delete selection",backend.itemCount()==0);
    auto base = backend.command({{"op","add"},{"type","rect"},{"w",50},{"h",50},{"fill","#ff0000"}});
    backend.command({{"op","add"},{"type","rect"},{"w",50},{"h",50},{"fill","#0000ff"}});
    backend.command({{"op","select"},{"ids",QStringList{base.value("id").toString()}}});
    QString png = scratch.filePath("pick.png");
    bool exported = backend.exportTo(png,"selection",96,false);
    QImage pick(png);
    check("Selection export excludes overlap",exported && !pick.isNull() && pick.pixelColor(pick.rect().center())==QColor(Qt::red));
    check("Reject malformed project",!backend.openFrom(png) && backend.itemCount()==2);
    backend.command({{"op","new"}});
    backend.command({{"op","add"},{"type","rect"},{"x",100},{"y",100},{"w",150},{"h",150}});
    key(Qt::Key_A,Qt::ControlModifier);
    backend.command({{"op","cut"},{"x1",175},{"y1",50},{"x2",175},{"y2",300}});
    check("Cut hit regions",backend.itemCount()==2 && backend.document().hitTestAll(QPointF(130,150),4).size()==1);
    backend.command({{"op","cut"},{"x1",50},{"y1",175},{"x2",300},{"y2",175}});
    check("Repeated cut",backend.itemCount()==4 && backend.document().hitTestAll(QPointF(130,150),4).size()==1);
    drag(Qt::LeftButton,QPointF(99,48),QPointF(99,48));
    check("Menu icon",root->property("openPanel").toString()=="file");
    key(Qt::Key_Escape,Qt::NoModifier);
    drag(Qt::LeftButton,QPointF(220,48),QPointF(220,48));
    check("工程名称不触发项目菜单",root->property("openPanel").toString().isEmpty());
    key(Qt::Key_Escape,Qt::NoModifier);
    key(Qt::Key_K,Qt::ControlModifier);
    auto window = qobject_cast<QQuickWindow*>(root);
    QKeyEvent rInput(QEvent::KeyPress, Qt::Key_R, Qt::NoModifier, "r");
    QCoreApplication::sendEvent(root,&rInput);
    check("Search accepts r",window->activeFocusItem() && window->activeFocusItem()->property("text").toString()=="r");
    key(Qt::Key_Escape,Qt::NoModifier);
    const double zoom = root->property("zoomPercent").toDouble();
    QWheelEvent wheel(QPointF(600,450),QPointF(600,450),QPoint(),QPoint(0,120),Qt::NoButton,Qt::ControlModifier,Qt::NoScrollPhase,false);
    QCoreApplication::sendEvent(root,&wheel);
    check("Wheel zoom",root->property("zoomPercent").toDouble()>zoom);
    const auto beforeBatch = backend.document().state();
    const QVariantMap addBox{{"op","add"},{"type","rect"},{"w",60},{"h",50}};
    auto batch = backend.command({{"op","batch"},{"commands",QVariantList{addBox,QVariantMap{{"op","invalid"}}}}});
    check("Failed batch restores document",!batch.value("ok").toBool() && beforeBatch==backend.document().state());
    backend.command({{"op","batch"},{"commands",QVariantList{addBox,addBox}}});
    const int added = backend.itemCount();
    backend.undo();
    check("Batch undo in one step",added==backend.itemCount()+2 && beforeBatch==backend.document().state());
    key(Qt::Key_Comma,Qt::ControlModifier);
    check("Settings shortcut",root->property("settingsOpen").toBool());
    QCoreApplication::processEvents();
    auto findVisualItem=[](const auto &self,QQuickItem *item,const QString &objectName)->QQuickItem * {
        if (item->objectName()==objectName) return item;
        for (auto *child:item->childItems()) {
            if (auto *match=self(self,child,objectName)) return match;
        }
        return nullptr;
    };
    auto clickItem = [&](const QString &name) {
        auto *item=findVisualItem(findVisualItem,testWindow->contentItem(),name);
        if (!item || !item->isVisible()) return false;
        const auto center=item->mapToScene({item->width()/2,item->height()/2});
        drag(Qt::LeftButton,center,center);
        return true;
    };
    auto *exportCategory=findVisualItem(findVisualItem,testWindow->contentItem(),QStringLiteral("settingsCategory2"));
    auto *namingChoice=root->findChild<QQuickItem *>("exportNamingChoice");
    check("设置默认显示画布与导航",namingChoice && !namingChoice->isVisible());
    if (exportCategory) {
        const auto center=exportCategory->mapToScene({exportCategory->width()/2,exportCategory->height()/2});
        drag(Qt::LeftButton,center,center);
    }
    check("点击导出分类显示文件名设置",namingChoice && namingChoice->isVisible());
    {
        auto *prefs=root->findChild<QObject *>("tracePreferences");
        const auto previous=prefs->property("theme");
        prefs->setProperty("theme","system");
        auto *hints=QGuiApplication::styleHints();
        hints->setColorScheme(Qt::ColorScheme::Dark);
        QCoreApplication::processEvents();
        check("深色系统默认暮紫",root->property("effectiveTheme")=="dusk");
        hints->setColorScheme(Qt::ColorScheme::Light);
        QCoreApplication::processEvents();
        check("浅色系统默认鸢尾",root->property("effectiveTheme")=="iris");
        hints->unsetColorScheme();
        auto visual=[&](const QString &name) {
            return findVisualItem(findVisualItem,testWindow->contentItem(),name);
        };
        for(int page=0;page<7;++page) {
            const bool opened=clickItem("settingsCategory"+QString::number(page));
            auto *body=visual("settingsBody"), *nav=visual("settingsNav");
            check("设置导航不越界 "+QString::number(page),opened && body && nav &&
                  nav->y()>=0 && nav->y()+nav->height()<=body->height()+1 &&
                  body->height()<=461);
        }
        auto luminance=[](QQuickItem *item) {
            auto c=item->property("color").value<QColor>();
            auto channel=[](double v){return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
            return .2126*channel(c.redF())+.7152*channel(c.greenF())+.0722*channel(c.blueF());
        };
        auto readable=[&](QQuickItem *fg,QQuickItem *bg,double threshold) {
            if(!fg || !bg) return false;
            auto a=luminance(fg),b=luminance(bg);
            return (std::max(a,b)+.05)/(std::min(a,b)+.05)>=threshold;
        };
        check("指针大小与反馈可调整",clickItem("cursorSize36") && prefs->property("cursorSize")==36
              && clickItem("cursorContrast") && prefs->property("cursorContrast").toBool());
        check("恢复默认指针",clickItem("cursorReset") && prefs->property("cursorSize")==28
              && !prefs->property("cursorContrast").toBool());
        check("外观分类打开",clickItem("settingsCategory5"));
        QImage lastPointer;
        for (const auto &id:QStringList{"iris","dusk","lagoon","aurora","ember","peony","cobalt","paper","ink"}) {
            check("外观色卡 "+id,clickItem("theme-"+id) && prefs->property("theme").toString()==id && root->property("effectiveTheme").toString()==id);
            const auto pointer=testWindow->contentItem()->cursor().pixmap().toImage();
            check("窗口指针随主题刷新 "+id,!pointer.isNull() && pointer!=lastPointer);
            lastPointer=pointer;
            auto *mark=visual("brandMark");
            check("品牌图标对比度 "+id,mark && readable(mark,mark->parentItem()->parentItem(),3));
            check("导出文字对比度 "+id,readable(visual("exportLabel"),visual("exportButton"),4.5));
        }
        check("恢复跟随系统",clickItem("theme-system") && prefs->property("theme")=="system");
        prefs->setProperty("theme",previous);
    }
    check("快捷键分类可打开",clickItem("settingsCategory3"));
    auto *shortcutPrefs=root->findChild<QObject *>("tracePreferences");
    const QVariant priorShortcuts=shortcutPrefs ? shortcutPrefs->property("shortcutOverrides") : QVariant();
    check("可录入选择工具快捷键",clickItem("shortcut-select"));
    key(Qt::Key_P,Qt::NoModifier);
    check("快捷键冲突被拒绝",shortcutPrefs && shortcutPrefs->property("shortcutOverrides")==priorShortcuts);
    key(Qt::Key_R,Qt::NoModifier);
    check("轮盘 R 键保留",shortcutPrefs && shortcutPrefs->property("shortcutOverrides")==priorShortcuts);
    key(Qt::Key_Escape,Qt::NoModifier);
    check("Esc 取消录入并保留设置窗口",root->property("settingsOpen").toBool());
    clickItem("shortcut-select");
    key(Qt::Key_F6,Qt::NoModifier);
    check("录入后保存快捷键设置",shortcutPrefs && shortcutPrefs->property("shortcutOverrides")!=priorShortcuts);
    key(Qt::Key_Escape,Qt::NoModifier);
    QCoreApplication::processEvents();
    key(Qt::Key_M,Qt::NoModifier);
    key(Qt::Key_V,Qt::NoModifier);
    const bool oldKeyInactive=root->property("currentTool").toString()=="rect";
    key(Qt::Key_F6,Qt::NoModifier);
    check("新快捷键生效，旧绑定释放",oldKeyInactive && root->property("currentTool").toString()=="select");
    if (shortcutPrefs) shortcutPrefs->setProperty("shortcutOverrides",priorShortcuts);

    check("点击底栏固定操作环",clickItem("ringStatus-main") && root->property("ringOpenedProbe").toBool());
    const auto initialCenter=root->property("ringCenterProbe").toPointF();
    mouse(QEvent::MouseMove,initialCenter,Qt::NoButton);
    check("常驻轮盘中心沿用普通选择箭头",testWindow->cursor().shape()==Qt::BitmapCursor &&
          testWindow->cursor().hotSpot()==QPoint(3,2));
    const QPointF shiftBy(68,38);
    drag(Qt::LeftButton,initialCenter,initialCenter+shiftBy);
    check("直接拖环心不会移动轮盘",root->property("ringCenterProbe").toPointF()==initialCenter);
    mouse(QEvent::MouseButtonPress,initialCenter);
    QEventLoop centerHold;
    QTimer::singleShot(360,&centerHold,&QEventLoop::quit);
    centerHold.exec();
    mouse(QEvent::MouseMove,initialCenter+shiftBy);
    const auto movedCenter=root->property("ringCenterProbe").toPointF();
    mouse(QEvent::MouseButtonRelease,initialCenter+shiftBy);
    check("长按环心后实时拖动",movedCenter==initialCenter+shiftBy &&
          root->property("ringCenterProbe").toPointF()==movedCenter);
    root->setProperty("currentTool","line");
    const auto selectSector=movedCenter+QPointF(0,-110);
    drag(Qt::LeftButton,selectSector,selectSector);
    check("点选命令后轮盘保持固定",root->property("ringOpenedProbe").toBool() &&
          root->property("currentTool").toString()=="select");
    const auto panBefore=root->property("panX").toDouble();
    drag(Qt::MiddleButton,QPointF(60,240),QPointF(108,240));
    check("固定状态仍可在环外平移画布",root->property("panX").toDouble()==panBefore+48);
    check("切换元件环保留轮盘位置",clickItem("ringStatus-library") &&
          root->property("ringCenterProbe").toPointF()==movedCenter);
    auto *subjectBoard=root->findChild<QQuickItem *>("drawingViewport");
    const auto catalog=backend.componentCatalog();
    for (const QString &subject : {QStringLiteral("物理"), QStringLiteral("数学"),
                                   QStringLiteral("化学"), QStringLiteral("常用")}) {
        const bool clicked=clickItem(QStringLiteral("ringSubject-")+subject);
        key(Qt::Key_1,Qt::NoModifier);
        key(Qt::Key_Return,Qt::NoModifier);
        const auto names=catalog.value(subject).toStringList();
        const bool toolPicked=subject==QStringLiteral("常用")
            ? root->property("currentTool").toString()=="pen"
            : subjectBoard && !names.isEmpty() && subjectBoard->property("pendingSymbol").toString()==names.first();
        check(QStringLiteral("固定元件环点击切换到")+subject,
              clicked && toolPicked && root->property("ringOpenedProbe").toBool());
    }
    root->setProperty("currentTool","line");
    key(Qt::Key_R,Qt::NoModifier);
    QCoreApplication::sendEvent(root,&up);
    check("轻点 R 收起固定轮盘",!root->property("ringOpenedProbe").toBool());
    check("点击底栏固定对象环",clickItem("ringStatus-object") && root->property("ringOpenedProbe").toBool());
    key(Qt::Key_Escape,Qt::NoModifier);
    check("Esc 收起固定轮盘并保留工具",!root->property("ringOpenedProbe").toBool() &&
          root->property("currentTool").toString()=="line");
    QCoreApplication::sendEvent(root,&rInput);
    QCoreApplication::sendEvent(root,&up);
    QCoreApplication::sendEvent(root,&rInput);
    QEventLoop libraryHold;
    QTimer::singleShot(420,&libraryHold,&QEventLoop::quit);
    libraryHold.exec();
    const bool clickedChemistry=clickItem(QStringLiteral("ringSubject-化学"));
    key(Qt::Key_1,Qt::NoModifier);
    QCoreApplication::sendEvent(root,&up);
    const auto chemistry=catalog.value(QStringLiteral("化学")).toStringList();
    check("按住 R 时点击切换学科并选用元件",clickedChemistry && subjectBoard && !chemistry.isEmpty() &&
          subjectBoard->property("pendingSymbol").toString()==chemistry.first() &&
          !root->property("ringOpenedProbe").toBool());
    key(Qt::Key_Escape,Qt::NoModifier);
    const auto customFolder=QUrl::fromLocalFile(scratch.path());
    const auto destination=backend.exportDestination(customFolder,"timestamp","png");
    const auto suggestedFile=destination.value("file").toUrl().toLocalFile();
    const QRegularExpression timestampPattern(QStringLiteral(R"(^\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}\.png$)"));
    check("默认目录和日期时间文件名用于导出",QFileInfo(suggestedFile).dir()==QDir(scratch.path()) &&
          timestampPattern.match(QFileInfo(suggestedFile).fileName()).hasMatch());
    auto *prefs=root->findChild<QObject *>("tracePreferences");
    auto *exportOptions=root->findChild<QObject *>("exportOptions");
    if (prefs && exportOptions) {
        const auto previousFormat=prefs->property("exportFormat");
        const auto previousDpi=prefs->property("exportDpi");
        const auto previousTransparency=prefs->property("exportTransparent");
        prefs->setProperty("exportFormat",QStringLiteral("png"));
        prefs->setProperty("exportDpi",300);
        prefs->setProperty("exportTransparent",true);
        root->setProperty("openPanel",QStringLiteral("export"));
        QCoreApplication::processEvents();
        check("导出菜单载入默认格式分辨率和透明度",
              exportOptions->property("format").toString()=="png" &&
              exportOptions->property("dpi").toInt()==300 &&
              exportOptions->property("transparentBackground").toBool());
        root->setProperty("openPanel",QString());
        prefs->setProperty("exportFormat",previousFormat);
        prefs->setProperty("exportDpi",previousDpi);
        prefs->setProperty("exportTransparent",previousTransparency);
    } else check("查找导出设置控件",false);
    backend.clearPartSelection();
    backend.command({{"op","new"}});
    const auto rectangle=backend.command({{"op","add"},{"type","rect"},{"x",100},{"y",90},{"w",220},{"h",140}});
    const auto rectangleId=rectangle.value("id").toString();
    check("长方形四条边分别可编辑",backend.selectPart(rectangleId) &&
          backend.partInfo().value("edges").toList().size()==4);
    backend.pickPart(0,-1);
    check("线宽、线型和双端箭头写入选中边",backend.editPart({
        {"width",0.8*4/3},{"pattern","dense"},{"cap","butt"},{"start","stealth"},{"end","circleOpen"},
        {"startLength",13},{"startWidth",7},{"opacity",0.35},{"stroke","#6441D6"}}));
    auto *editable=backend.document().find(rectangleId);
    check("未修改相邻边的样式",editable && editable->edges.at(1).style.isEmpty());
    if (editable && editable->edges.size()==4) {
        const int point=editable->edges.at(0).to;
        check("相邻边共享同一个端点",editable->edges.at(1).from==point);
        backend.pickPart(-1,point);
        check("移动共享节点",backend.editPart({{"x",345},{"y",82}}));
        editable=backend.document().find(rectangleId);
        check("两条边更新到同一坐标",editable->edgePath(editable->edges.at(0)).pointAtPercent(1)
            == editable->edgePath(editable->edges.at(1)).pointAtPercent(0));
    }
    const auto editedPath=scratch.filePath("local-edit.trace");
    check("局部编辑工程保存",backend.saveTo(editedPath));
    check("局部编辑工程重新打开",backend.openFrom(editedPath));
    editable=backend.document().find(rectangleId);
    check("边样式在重开后保留",editable && !editable->edges.isEmpty() &&
          editable->edges.at(0).style.value("end").toString()=="circleOpen");
    check("编辑边导出 SVG",backend.exportTo(scratch.filePath("local-edit.svg"),"all",96,false));
    const auto library=backend.command({{"op","add"},{"type","三棱镜"},{"x",400},{"y",220}});
    check("常用元件可拆成线与点",backend.selectPart(library.value("id").toString()) &&
           backend.partInfo().value("edges").toList().size()>3);
    for (const auto &name : backend.commonComponents()) {
        const auto symbol=backend.command({{"op","add"},{"type",name}});
        check("常用元件可编辑："+name,backend.selectPart(symbol.value("id").toString()));
    }
    auto shape=backend.command({{"op","add"},{"type","curve"},{"form","cubic"},{"points",QVariantList{
        QVariantList{0,0},QVariantList{30,10},QVariantList{70,0}}}});
    const auto curveId=shape.value("id").toString();
    const auto *joined=backend.document().find(curveId);
    if (joined && joined->edges.size()==2) {
        backend.selectPart(curveId);
        backend.pickPart(-1,joined->edges.at(0).to);
        check("共享曲线节点可设为对称",backend.editPart({{"nodeMode","symmetric"}}));
        backend.pickPart(0,-1);
        backend.editPart({{"handle",2},{"x",20},{"y",30}});
        joined=backend.document().find(curveId);
        const auto center=joined->nodes.at(joined->edges.at(0).to);
        check("拖动控制柄时对称柄同步",joined->edges.at(0).c2+joined->edges.at(1).c1==2*center);
    } else check("共享曲线测试图元构建",false);
    trace::Item arrow;
    arrow.kind=trace::Kind::Path;
    arrow.points=QPolygonF{{30,30},{130,30}};
    arrow.width=10;
    arrow.stroke=Qt::black;
    arrow.lineStyle={{"start","triangle"},{"end","stealth"},{"startLength",18},{"endLength",18},
                     {"startWidth",19},{"endWidth",19},{"cap","square"}};
    arrow.ensureEdges();
    QImage arrowImage(160,60,QImage::Format_ARGB32_Premultiplied);
    arrowImage.fill(Qt::transparent);
    {
        QPainter painter(&arrowImage);
        trace::ArtworkRenderer::paintItem(&painter,arrow);
    }
    check("双端箭头外没有露出的线身",arrowImage.pixelColor(27,30).alpha()==0 &&
          arrowImage.pixelColor(133,30).alpha()==0);
    check("箭头与线身接合连续",arrowImage.pixelColor(47,30).alpha()==255 &&
          arrowImage.pixelColor(113,30).alpha()==255);
    const auto defaultLine=backend.command({{"op","add"},{"type","path"},{"points",QVariantList{QVariantList{30,30},QVariantList{130,30}}}});
    const auto *fresh=backend.document().find(defaultLine.value("id").toString());
    check("新线默认黑色",fresh && fresh->stroke==Qt::black);
    const QString freshId=defaultLine.value("id").toString();
    check("新建单条线显示线段选中态",backend.selectedPart().id==freshId && backend.selectedPart().edge==0);
    backend.selectPart(freshId,-1,0);
    check("单条线仍可直接选择端点",backend.selectedPart().node==0);
    backend.command({{"op","select"},{"ids",QStringList{freshId}}});
    check("对象选中入口统一显示线段",backend.selectedPart().id==freshId && backend.selectedPart().edge==0);
    check("直接修改选中线的描边",backend.editPart({{"width",2.0}}));
    backend.command({{"op","select"},{"ids",QStringList{freshId,rectangleId}}});
    check("多对象选择继续使用包围框",backend.selectedCount()==2 && backend.selectedPart().id.isEmpty());
    fresh=backend.document().find(freshId);
    QImage plainImage(160,60,QImage::Format_ARGB32_Premultiplied);
    plainImage.fill(Qt::transparent);
    if(fresh){
        auto thick=*fresh;
        thick.width=10;
        if (!thick.edges.isEmpty()) thick.edges.first().style.remove("width");
        QPainter painter(&plainImage);
        trace::ArtworkRenderer::paintItem(&painter,thick);
    }
    check("默认线身为平头",plainImage.pixelColor(27,30).alpha()==0 &&
          plainImage.pixelColor(31,30)==QColor(Qt::black));
    auto *viewport=root->findChild<trace::BoardItem *>("drawingViewport");
    if (viewport) {
        backend.command({{"op","new"}});
        root->setProperty("zoomPercent",100);
        for (double dpr:{1.,1.5,2.}) {
            bool stable=true;
            for (int size:{22,28,36}) {
                trace::ToolCursor style;
                style.size=size; style.dpr=dpr; style.accent=QColor("#6945dd");
                style.shape=trace::ToolCursor::Scissors;
                const auto tip=style.render().hotSpot();
                for (int angle:{0,45,90,180,270}) {
                    style.angle=angle;
                    style.active=angle!=0;
                    const auto cursor=style.render();
                    const auto pixmap=cursor.pixmap();
                    stable &= cursor.hotSpot()==tip && !pixmap.isNull() &&
                              pixmap.toImage().pixelColor((QPointF(tip)*dpr).toPoint()).alpha()>0;
                }
            }
            check("剪刀刀尖定位 DPR "+QString::number(dpr),stable);
        }
        const auto cursorCenter=viewport->viewOrigin();
        root->setProperty("currentTool","text");
        mouse(QEvent::MouseMove,cursorCenter,Qt::NoButton);
        check("画布接管文字指针",viewport->cursor().hotSpot()==QPoint(12,14) &&
              testWindow->cursor().hotSpot()==QPoint(12,14));
        mouse(QEvent::MouseMove,QPointF(50,50),Qt::NoButton);
        check("顶栏空白使用普通选择箭头",testWindow->cursor().shape()==Qt::BitmapCursor &&
              testWindow->cursor().hotSpot()==QPoint(3,2));
        mouse(QEvent::MouseMove,cursorCenter,Qt::NoButton);
        check("返回画布恢复文字指针",testWindow->cursor().hotSpot()==QPoint(12,14));
        root->setProperty("currentTool","select");
        for (const auto &pt:QList<QPointF>{{250,180},{900,90},{700,40},{50,50},{250,530}}) {
            mouse(QEvent::MouseMove,pt,Qt::NoButton);
            check(QString("普通选择指针 %1,%2").arg(pt.x()).arg(pt.y()),
                  testWindow->cursor().shape()==Qt::BitmapCursor && testWindow->cursor().hotSpot()==QPoint(3,2));
        }
        auto *pointerPrefs=root->findChild<QObject *>("tracePreferences");
        testWindow->setCursor(Qt::ArrowCursor);
        check("控件显式普通箭头沿用选择指针",testWindow->cursor().shape()==Qt::BitmapCursor);
        pointerPrefs->setProperty("cursorSize",36);
        QCoreApplication::processEvents();
        check("窗口普通箭头同步大号设置",testWindow->cursor().hotSpot()==QPoint(4,3));
        pointerPrefs->setProperty("cursorSize",28);
        mouse(QEvent::MouseMove,QPointF(100,50),Qt::NoButton);
        check("菜单按钮保留手形",testWindow->cursor().shape()==Qt::PointingHandCursor);
        mouse(QEvent::MouseMove,cursorCenter,Qt::NoButton);
        check("离开菜单恢复选择指针",testWindow->cursor().hotSpot()==QPoint(3,2));
        trace::Item cutBox;
        cutBox.kind=trace::Kind::Rect;
        cutBox.pos={-100,-30};cutBox.w=60;cutBox.h=60;
        backend.addDrawnItem(cutBox);
        cutBox.pos={40,-30};
        backend.addDrawnItem(cutBox);
        backend.selectCanvasItems({});
        root->setProperty("currentTool","cut");
        auto *cutHint=root->findChild<QQuickItem*>("modifierHintText");
        check("HINT 切割可直接选择",cutHint && cutHint->isVisible() && cutHint->property("text").toString().contains("点选或框选"));
        const auto leftBox=cursorCenter-QPointF(70,0);
        const auto rightBox=cursorCenter+QPointF(70,0);
        drag(Qt::LeftButton,leftBox,leftBox);
        check("HINT 已选后说明开放切口",cutHint && cutHint->property("text").toString().contains("开放切口"));
        check("切割工具直接单选",backend.document().selection.size()==1 && viewport->tool()=="cut");
        auto shiftCut=[&](QPointF start,QPointF end) {
            mouse(QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::ShiftModifier);
            if (start!=end) mouse(QEvent::MouseMove,end,Qt::LeftButton,Qt::ShiftModifier);
            mouse(QEvent::MouseButtonRelease,end,Qt::LeftButton,Qt::ShiftModifier);
        };
        shiftCut(rightBox,rightBox);
        check("切割工具加选",backend.document().selection.size()==2);
        shiftCut(rightBox,rightBox);
        check("切割工具减选",backend.document().selection.size()==1);
        shiftCut(rightBox-QPointF(40,40),rightBox+QPointF(40,40));
        check("切割工具追加框选不切开",backend.document().selection.size()==2 && backend.itemCount()==2);
        drag(Qt::LeftButton,cursorCenter,cursorCenter);
        check("空白单击清空选区并保留工具",!backend.hasSelection() && viewport->tool()=="cut");
        drag(Qt::LeftButton,leftBox-QPointF(40,40),rightBox+QPointF(40,40));
        check("无选区拖动框选",backend.document().selection.size()==2 && backend.itemCount()==2);
        mouse(QEvent::MouseButtonPress,leftBox-QPointF(60,0));
        auto tip=viewport->cursor().hotSpot();
        mouse(QEvent::MouseMove,rightBox+QPointF(60,0));
        check("真实切割拖动保持刀尖",viewport->cursor().hotSpot()==tip && tip.x()>28);
        mouse(QEvent::MouseButtonRelease,rightBox+QPointF(60,0));
        check("多选后直接切割并保留工具",backend.itemCount()==4 && viewport->tool()=="cut");
        backend.command({{"op","new"}});
        root->setProperty("currentTool","select");
        check("选择工具恢复箭头",viewport->cursor().hotSpot()==QPoint(3,2));
        const auto snapBefore=root->property("snapOn");
        root->setProperty("snapOn",true);
        auto *cursorPrefs=root->findChild<QObject *>("tracePreferences");
        cursorPrefs->setProperty("snapMarkers",false);
        trace::Item ellipse;
        ellipse.kind=trace::Kind::Ellipse;
        ellipse.pos={-50,-50}; ellipse.w=ellipse.h=100;
        backend.addDrawnItem(ellipse);
        root->setProperty("currentTool","line");
        mouse(QEvent::MouseButtonPress,cursorCenter+QPointF(100,0));
        mouse(QEvent::MouseMove,cursorCenter+QPointF(26,44));
        check("隐藏标记保留切点吸附",QLineF(viewport->dragCursor(),QPointF(25,25*std::sqrt(3.))).length()<.01);
        mouse(QEvent::MouseButtonRelease,cursorCenter+QPointF(26,44));
        cursorPrefs->setProperty("snapMarkers",true);
        backend.command({{"op","new"}});
        trace::Item line;
        line.kind=trace::Kind::Path; line.pos={40,0};
        line.points={{-90,-30},{60,20}};
        backend.addDrawnItem(line);
        line.points={{-50,50},{30,-30}};
        backend.addDrawnItem(line);
        root->setProperty("currentTool","line");
        mouse(QEvent::MouseButtonPress,cursorCenter+QPointF(110,100));
        mouse(QEvent::MouseMove,cursorCenter+QPointF(42,3));
        check("线段交点吸附",viewport->dragCursor()==QPointF(40,0));
        mouse(QEvent::MouseButtonRelease,cursorCenter+QPointF(42,3));
        root->setProperty("snapOn",snapBefore);
        root->setProperty("currentTool","select");
        backend.command({{"op","new"}});
        const QSizeF normal(viewport->width(),viewport->height());
        const QPointF screenCenter(normal.width()/2,normal.height()/2);
        trace::Item viewSample;
        viewSample.kind=trace::Kind::Rect;
        viewSample.pos={4200,-1700};
        viewSample.w=220; viewSample.h=110;
        backend.addDrawnItem(viewSample);
        const auto content=backend.document().contentBounds();
        const auto centered=[&] {
            return QLineF(viewport->viewOrigin()+content.center()*viewport->viewScale(),screenCenter).length()<0.01;
        };
        const bool oldGrid=viewport->property("showGrid").toBool();
        const bool oldSnap=viewport->property("snapGrid").toBool();
        auto *gridButton=findVisualItem(findVisualItem,testWindow->contentItem(),"toggleGrid");
        if (gridButton) {
            root->setProperty("showHint","");
            const auto pos=gridButton->mapToScene({gridButton->width()/2,gridButton->height()/2});
            QMouseEvent hoverGrid(QEvent::MouseMove,pos,testWindow->mapToGlobal(pos.toPoint()),
                                  Qt::NoButton,Qt::NoButton,Qt::NoModifier);
            QCoreApplication::sendEvent(testWindow,&hoverGrid);
            QEventLoop dwell;
            QTimer::singleShot(560,&dwell,&QEventLoop::quit);
            dwell.exec();
        }
        auto *gridHelp=root->findChild<QQuickItem*>("contextHint");
        check("HINT 网格显示与吸附区分",gridButton && gridHelp && gridHelp->property("scenario").toString()=="H256");
        const auto gridRevision=backend.revision;
        check("侧边网格显示独立于吸附",clickItem("toggleGrid") &&
              backend.revision>gridRevision &&
              viewport->property("showGrid").toBool()!=oldGrid &&
              viewport->property("snapGrid").toBool()==oldSnap &&
              clickItem("toggleGrid") && viewport->property("showGrid").toBool()==oldGrid);
        check("侧边适应窗口放大远处小图并居中",clickItem("fitWindow") && centered() &&
              viewport->viewScale()>1 && content.height()*viewport->viewScale()<normal.height());
        const auto fitted=viewport->viewScale();
        check("重回中心保留非整数缩放并显示绝对原点",clickItem("centerOrigin") &&
              viewport->viewScale()==fitted && viewport->viewOrigin()==screenCenter);
        key(Qt::Key_0,Qt::ControlModifier);
        check("Ctrl+0 与适应窗口一致",centered() && viewport->viewScale()==fitted);
        viewSample.pos={-2500,3100};
        backend.addDrawnItem(viewSample);
        const auto all=backend.document().contentBounds();
        check("适应窗口缩小并容纳所有图形",clickItem("fitWindow") && viewport->viewScale()<1 &&
              viewport->viewScale()*all.width()<=normal.width() &&
              viewport->viewScale()*all.height()<=normal.height() &&
              QLineF(viewport->viewOrigin()+all.center()*viewport->viewScale(),screenCenter).length()<0.01);
        backend.command({{"op","new"}});
        root->setProperty("zoomPercent",100);
        const auto originPatch = [&] {
            QImage frame(normal.toSize(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::white);
            QPainter painter(&frame);
            viewport->paint(&painter);
            painter.end();
            return frame.copy(QRect(viewport->viewOrigin().toPoint() - QPoint(24, 24), QSize(49, 49)));
        };
        const auto initialOrigin = viewport->viewOrigin();
        const auto initialPatch = originPatch();
        const QPoint patchCenter(24, 24);
        bool symmetricDashes = true;
        for (const QPoint &direction : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
            for (int offset : {5, 10, 15, 20})
                symmetricDashes &= initialPatch.pixelColor(patchCenter + direction * offset).red() < 245;
            for (int offset : {8, 13, 18, 23})
                symmetricDashes &= initialPatch.pixelColor(patchCenter + direction * offset) == QColor(Qt::white);
        }
        check("原点十字四臂等长，短线和间隔均匀", symmetricDashes);
        root->setProperty("panX", 40);
        root->setProperty("panY", -24);
        root->setProperty("zoomPercent", 800);
        check("原点标记随平移定位且缩放时尺寸固定",
              viewport->viewOrigin() == initialOrigin + QPointF(40, -24) &&
              viewport->toScene(viewport->viewOrigin()).isNull() &&
              initialPatch.pixelColor(24, 24) == QColor("#6441D6") &&
              initialPatch == originPatch() && backend.itemCount() == 0);
        root->setProperty("panX", 0);
        root->setProperty("panY", 0);
        root->setProperty("zoomPercent",1600);
        QCoreApplication::processEvents();
        check("1600% 时纹理尺寸只由视口决定",
              viewport->viewScale()==16 && QSizeF(viewport->width(),viewport->height())==normal &&
              viewport->textureSize().isEmpty());
        // Keep the thin-line sampling region clear of the origin marker.
        const QPointF pixel(normal.width()/2,normal.height()/2 + 35);
        const auto center=viewport->toScene(pixel);
        check("缩放后的屏幕坐标可逆",viewport->viewOrigin()+center*viewport->viewScale()==pixel);
        backend.command({{"op","add"},{"type","path"},{"x",center.x()-6},{"y",center.y()-3},
                         {"width",0.5},{"points",QVariantList{QVariantList{0,0},QVariantList{12,6}}}});
        backend.command({{"op","select"},{"clear",true}});
        QImage viewImage(normal.toSize(),QImage::Format_ARGB32_Premultiplied);
        viewImage.fill(Qt::white);
        {
            QPainter viewPainter(&viewImage);
            viewport->paint(&viewPainter);
        }
        int solid=0,transition=0;
        for (int x=int(pixel.x())-14;x<=int(pixel.x())+34;++x) {
            const int shade=viewImage.pixelColor(x,int(pixel.y())+5).red();
            if (shade<8) ++solid;
            else if (shade<247) ++transition;
        }
        results.append(QVariantMap{{"name",QStringLiteral("1600% 细斜线在视口重新抗锯齿")},
            {"ok",solid>=10 && transition<=4},{"detail",QStringLiteral("实色像素 %1，过渡像素 %2").arg(solid).arg(transition)}});
        root->setProperty("zoomPercent",100);
    } else check("获取视口用于缩放验收",false);
    if (viewport && exportOptions) {
        backend.command({{"op","new"}});
        root->setProperty("zoomPercent",200);
        root->setProperty("panX",40);
        trace::Item sample;
        sample.kind=trace::Kind::Rect;
        sample.pos=viewport->toScene({380,340});
        sample.w=30; sample.h=20; sample.fill=Qt::red;
        backend.addDrawnItem(sample);
        root->setProperty("openPanel","export");
        exportOptions->setProperty("scope","crop");
        QMetaObject::invokeMethod(exportOptions,"cropRequested");
        auto *crop=root->findChild<QQuickItem *>("exportCropPreview");
        auto bounds=[&]() { return crop ? crop->property("bounds").toRectF() : QRectF(); };
        const auto start=viewport->mapToScene(QPointF(300,260));
        const auto end=start+QPointF(320,180);
        drag(Qt::LeftButton,end,start);
        const auto original=QRectF(viewport->toScene({300,260}),QSizeF(160,90));
        check("导出框选反向拖动松手后保留预览",crop && crop->isVisible() && bounds()==original);
        const auto preview=testWindow->grabWindow();
        const auto pixelAt=[&](QPointF point) {
            return preview.pixelColor((point*preview.devicePixelRatio()).toPoint());
        };
        check("预览仅压暗框外，框内隐藏选中中心点并保留原色",!preview.isNull() &&
              pixelAt(start+QPointF(110,100))==QColor(Qt::red) &&
              pixelAt(start+QPointF(40,40))==QColor(Qt::white) &&
              pixelAt(start-QPointF(40,40)).lightness()<210);
        const auto right=end-QPointF(0,90);
        mouse(QEvent::MouseButtonPress,right);
        mouse(QEvent::MouseMove,right+QPointF(40,30));
        check("拖动导出右边实时改变宽度",bounds()==original.adjusted(0,0,20,0));
        mouse(QEvent::MouseButtonRelease,right+QPointF(40,30));
        drag(Qt::LeftButton,start,start-QPointF(20,10));
        const auto adjusted=original.adjusted(-10,-5,20,0);
        check("拖动导出左上角保持对角固定",bounds()==adjusted);
        drag(Qt::LeftButton,start+QPointF(90,50),start+QPointF(120,70));
        const auto moved=adjusted.translated(15,10);
        check("移动导出范围保留尺寸",bounds()==moved);
        const auto path=scratch.filePath("crop-preview.png");
        check("预览范围按画布坐标导出",backend.exportTo(path,"crop",96,false,bounds()) &&
              QImage(path).size()==moved.size().toSize() &&
              QImage(path).pixelColor(50,45)==QColor(Qt::red));
        drag(Qt::LeftButton,{200,180},{280,220});
        check("框外拖动可重新框选",bounds().size()==QSizeF(40,20));
        key(Qt::Key_Escape,Qt::NoModifier);
        check("Esc 退出导出预览并清空范围",!root->property("croppingExport").toBool() &&
              bounds().isEmpty() && !viewport->exportPreview());
        root->setProperty("zoomPercent",100);
        root->setProperty("panX",0);
    }
    auto *edgeBar=root->findChild<QQuickItem *>("edgeQuickBar");
    auto *objectBar=root->findChild<QQuickItem *>("selectionQuickBar");
    auto *rail=root->findChild<QQuickItem *>("canvasQuickRail");
    auto barClearsRail=[&](QQuickItem *bar) {
        if (!bar || !rail || !bar->isVisible()) return false;
        const auto left=bar->mapToScene(QPointF(0,0)).x();
        const auto right=bar->mapToScene(QPointF(bar->width(),0)).x();
        return left>=0 && right+11.9<=rail->mapToScene(QPointF(0,0)).x();
    };
    for (int windowWidth : {1600,1100}) {
        testWindow->resize(windowWidth,testWindow->height());
        root->setProperty("zoomPercent",1600);
        backend.command({{"op","add"},{"type","path"}});
        QCoreApplication::processEvents();
        check(QStringLiteral("边属性与吸附按钮保持间距 (%1)").arg(windowWidth),barClearsRail(edgeBar));
        backend.command({{"op","add"},{"type","rect"},{"w",50},{"h",50}});
        QCoreApplication::processEvents();
        check(QStringLiteral("对象属性与吸附按钮保持间距 (%1)").arg(windowWidth),barClearsRail(objectBar));
        auto *help=root->findChild<QQuickItem*>("contextHint");
        const bool wasOpen=root->property("inspectorOpen").toBool();
        for (bool open : {true,false}) {
            root->setProperty("inspectorOpen",open);
            QCoreApplication::processEvents();
            check(QStringLiteral("操作提示固定窗口右下角 (%1, 侧栏%2)").arg(windowWidth).arg(open),
                  help && help->width()>125 &&
                  qAbs(help->x()+help->width()-windowWidth+23)<1 &&
                  help->x()>=windowWidth/2+qMin(650,windowWidth-496)/2+12 &&
                  help->y()>testWindow->height()-123 &&
                  qAbs(help->y()+help->height()/2-testWindow->height()+83)<1);
        }
        root->setProperty("inspectorOpen",wasOpen);
    }
    const int right=testWindow->width()-3;
    const int bottom=testWindow->height()-3;
    struct ResizeCursorCheck { QPoint pos; Qt::CursorShape cursor; };
    const ResizeCursorCheck resizeCursors[] = {
        {{3,bottom/2},Qt::SizeHorCursor}, {{right,bottom/2},Qt::SizeHorCursor},
        {{right/2,3},Qt::SizeVerCursor}, {{right/2,bottom},Qt::SizeVerCursor},
        {{3,3},Qt::SizeFDiagCursor}, {{right,bottom},Qt::SizeFDiagCursor},
        {{right,3},Qt::SizeBDiagCursor}, {{3,bottom},Qt::SizeBDiagCursor}
    };
    for (const auto &probe : resizeCursors) {
        QMouseEvent hover(QEvent::MouseMove,probe.pos,testWindow->mapToGlobal(probe.pos),
                          Qt::NoButton,Qt::NoButton,Qt::NoModifier);
        QCoreApplication::sendEvent(testWindow,&hover);
        check(QStringLiteral("窗口边缘缩放光标 (%1,%2)").arg(probe.pos.x()).arg(probe.pos.y()),
              testWindow->cursor().shape()==probe.cursor);
    }
    backend.command({{"op","new"}});
    backend.command({{"op","add"},{"type","rect"},{"x",-6000},{"y",8000},{"w",40},{"h",30},
                     {"fill","#ff0000"}});
    const auto cropPath = scratch.filePath("infinite-crop.png");
    const bool cropExported = backend.exportTo(cropPath,"crop",96,true,QRectF(-6020,7980,80,80));
    const QImage cropImage(cropPath);
    check("手动裁切远离原画布的图形",cropExported && cropImage.size()==QSize(80,80) &&
          cropImage.pixelColor(30,30)==QColor("#ff0000") && cropImage.pixelColor(2,2).alpha()==0);
    const auto selectionPath = scratch.filePath("infinite-selection.png");
    check("选中图形可透明导出",backend.exportTo(selectionPath,"selection",96,true) &&
          QImage(selectionPath).pixelColor(0,0).alpha()==0);
    backend.addBoard();
    backend.command({{"op","add"},{"type","rect"},{"w",100},{"h",40}});
    backend.switchBoard(0);
    backend.undo();
    check("在当前画板撤销不影响另一画板",backend.itemCount()==0 && backend.switchBoard(1) && backend.itemCount()==1);
    auto *addBoardButton=root->findChild<QQuickItem *>("addBoardButton");
    const int oldBoardCount=backend.boardCount();
    if (addBoardButton) {
        const auto buttonCenter=addBoardButton->mapToScene(
            QPointF(addBoardButton->width()/2,addBoardButton->height()/2));
        drag(Qt::LeftButton,buttonCenter,buttonCenter);
    }
    check("左下角加号实际打开新的空白画板",backend.boardCount()==oldBoardCount+1 &&
          backend.activeBoard()==oldBoardCount && backend.itemCount()==0);
    auto *boardMenu=root->findChild<QObject *>("boardSwitchMenu");
    const int beforeSwitch=backend.activeBoard();
    const bool switcherClicked=clickItem("boardSwitcher");
    auto *activeChoice=findVisualItem(findVisualItem,testWindow->contentItem(),
                                       "boardChoice-"+QString::number(beforeSwitch));
    auto *boardNavigation=root->findChild<QQuickItem *>("boardNavigation");
    check("画板菜单在胶囊上方展开并标记当前画板",switcherClicked && boardMenu &&
          boardMenu->property("visible").toBool() && activeChoice && activeChoice->property("currentChoice").toBool() &&
          boardNavigation && boardMenu->property("y").toDouble()+boardMenu->property("height").toDouble()<boardNavigation->y());
    check("点击画板菜单切换画板",clickItem("boardChoice-0") && backend.activeBoard()==0 &&
          !boardMenu->property("visible").toBool());
    clickItem("boardSwitcher");
    key(Qt::Key_Escape,Qt::NoModifier);
    check("Esc 收起画板菜单并保留当前画板",boardMenu && !boardMenu->property("visible").toBool() &&
          backend.activeBoard()==0);

    if (viewport) {
        backend.command({{"op","new"}});
        key(Qt::Key_V,Qt::NoModifier);
        const auto origin = viewport->toScene(QPointF(120,200));
        const auto first = backend.command({{"op","add"},{"type","rect"},{"x",origin.x()},
                                            {"y",origin.y()},{"w",55},{"h",45}}).value("id").toString();
        const auto second = backend.command({{"op","add"},{"type","rect"},{"x",origin.x()+105},
                                             {"y",origin.y()+26},{"w",68},{"h",60}}).value("id").toString();
        const auto firstPoint = viewport->mapToScene(QPointF(144,221));
        const auto secondPoint = viewport->mapToScene(QPointF(254,250));
        auto *menu = root->findChild<QObject *>("objectContextMenu");
        const auto menuOpen = [&] { return menu && menu->property("visible").toBool(); };
        backend.command({{"op","select"},{"ids",QStringList{second}}});
        drag(Qt::RightButton,firstPoint,firstPoint+QPointF(42,0));
        check("右键拖动不打开菜单或更改选区",!menuOpen() && backend.document().selection.contains(second));
        drag(Qt::RightButton,firstPoint,firstPoint);
        check("右键图形选中该图形并打开菜单",menuOpen() && backend.selectedCount()==1 &&
              backend.document().selection.contains(first));
        auto *duplicateRow = findVisualItem(findVisualItem,testWindow->contentItem(),"contextDuplicate");
        const auto rowOrigin = duplicateRow ? duplicateRow->mapToScene({0,0}) : QPointF();
        check("图形右键菜单定位在指针处",menu && duplicateRow &&
              qAbs(rowOrigin.x()-(firstPoint.x()+7)) < 1 &&
              qAbs(menu->property("y").toDouble()-(firstPoint.y()+4)) < 1 &&
              rowOrigin.y() > firstPoint.y() && rowOrigin.y() < firstPoint.y()+160);
        key(Qt::Key_Escape,Qt::NoModifier);
        check("Esc 关闭图形菜单并保留选区",!menuOpen() && backend.document().selection.contains(first));
        drag(Qt::RightButton,firstPoint,firstPoint);
        check("图形菜单可创建副本",clickItem("contextDuplicate") && !menuOpen() && backend.itemCount()==3);
        backend.command({{"op","undo"}});
        drag(Qt::RightButton,firstPoint,firstPoint);
        if (clickItem("contextOrderMenuEntry")) {
            QEventLoop submenuWait;
            QTimer::singleShot(300,&submenuWait,&QEventLoop::quit);
            submenuWait.exec();
        }
        check("叠放子菜单可置于顶层",clickItem("contextBringToFront") &&
              backend.document().items.constLast().id==first);
        drag(Qt::RightButton,firstPoint,firstPoint);
        check("图形菜单导出默认选中范围",clickItem("contextExportSelection") && exportOptions &&
              root->property("openPanel").toString()=="export" && exportOptions->property("scope").toString()=="selection");
        key(Qt::Key_Escape,Qt::NoModifier);
        backend.command({{"op","select"},{"ids",QStringList{first,second}}});
        drag(Qt::RightButton,secondPoint,secondPoint);
        check("右键已选图形保留多选",menuOpen() && backend.selectedCount()==2);
        if (clickItem("contextAlignMenuEntry")) {
            QEventLoop submenuWait;
            QTimer::singleShot(300,&submenuWait,&QEventLoop::quit);
            submenuWait.exec();
        }
        const bool pickedAlignment = clickItem("contextAlignBottom");
        const auto *firstItem = backend.document().find(first);
        const auto *secondItem = backend.document().find(second);
        check("对齐子菜单可执行底端对齐",pickedAlignment && firstItem && secondItem &&
              qAbs(firstItem->selectionBounds().bottom()-secondItem->selectionBounds().bottom()) < 0.001);
        key(Qt::Key_Escape,Qt::NoModifier);
        backend.command({{"op","select"},{"ids",QStringList{first,second}}});
        // Use the menu's actual open path even where floating controls cover the canvas.
        const auto oldSize=testWindow->size();
        testWindow->resize(1100,720);
        const bool inspectorWasOpen=root->property("inspectorOpen").toBool();
        const auto previousTab=root->property("inspectorTab");
        root->setProperty("inspectorOpen",true);
        root->setProperty("inspectorTab","style");
        QQmlExpression metricsExpression(QQmlEngine::contextForObject(root),root,"Theme.uiMetrics");
        auto *metrics=metricsExpression.evaluate().value<QObject*>();
        const QFont normalFont=metrics ? metrics->property("font").value<QFont>() : QFont();
        auto largeFont=normalFont;
        largeFont.setPixelSize(21);
        if (metrics) metrics->setProperty("font",largeFont);
        auto settlePanel=[] {
            QEventLoop loop;
            QTimer::singleShot(80,&loop,&QEventLoop::quit);
            loop.exec();
        };
        settlePanel();
        auto *stylePanel=root->findChild<QQuickItem*>("objectPropertiesPanel");
        auto *unionAction=findVisualItem(findVisualItem,testWindow->contentItem(),"inspectorBoolean-union");
        auto *divideAction=findVisualItem(findVisualItem,testWindow->contentItem(),"inspectorBoolean-divide");
        bool actionsFit=metrics && stylePanel && unionAction && divideAction && unionAction->isVisible() &&
                        divideAction->isVisible() && stylePanel->property("narrow").toBool();
        for (const auto &name:{"union","subtract","intersect","xor","divide"}) {
            auto *action=findVisualItem(findVisualItem,testWindow->contentItem(),"inspectorBoolean-"+QString::fromLatin1(name));
            actionsFit=actionsFit && action && action->mapToItem(stylePanel,{0,0}).x()>=-1 &&
                action->mapToItem(stylePanel,{action->width(),0}).x()<=stylePanel->width()+1;
        }
        check("最小窗口 21 px 字体下形状运算换行且没有横向溢出",actionsFit &&
              divideAction->mapToScene({0,0}).y()>unionAction->mapToScene({0,0}).y());
        if (stylePanel) stylePanel->forceActiveFocus();
        key(Qt::Key_F6,Qt::NoModifier);
        for(int n=0;n<32 && unionAction && !unionAction->hasActiveFocus();++n)
            key(Qt::Key_Right,Qt::NoModifier);
        check("键盘导航形状运算只预览不修改",unionAction && unionAction->hasActiveFocus() &&
            unionAction->property("previewing").toBool() && backend.itemCount()==2);
        key(Qt::Key_Escape,Qt::NoModifier);
        check("Esc 退出按钮键盘预览",unionAction && !unionAction->hasActiveFocus() && backend.itemCount()==2);
        root->setProperty("inspectorTab",previousTab);
        root->setProperty("inspectorOpen",inspectorWasOpen);
        QCoreApplication::processEvents();
        for (const QPointF &corner : {QPointF(2,2),QPointF(1098,2),QPointF(2,718),QPointF(1098,718)}) {
            const bool opened=menu && QMetaObject::invokeMethod(menu,"openAt",
                Q_ARG(QVariant,QVariant(corner)),Q_ARG(QVariant,QVariant(false)),Q_ARG(QVariant,QVariant()));
            settlePanel();
            QString diagnostic;
            const auto inside=[&](const QString &name) {
                auto *entry=findVisualItem(findVisualItem,testWindow->contentItem(),name);
                if (!entry || !entry->isVisible()) {
                    diagnostic=name+" hidden";
                    return false;
                }
                const QRectF area(entry->mapToScene(QPointF()),QSizeF(entry->width(),entry->height()));
                if (QRectF(0,0,testWindow->width(),testWindow->height()).contains(area)) return true;
                diagnostic=QString("%1 (%2,%3) %4x%5").arg(name).arg(area.x()).arg(area.y())
                    .arg(area.width()).arg(area.height());
                return false;
            };
            const bool primary=opened && inside("contextAlignMenuEntry");
            if (primary && clickItem("contextAlignMenuEntry")) {
                QEventLoop wait;
                QTimer::singleShot(300,&wait,&QEventLoop::quit);
                wait.exec();
            }
            const bool bothInside=primary && inside("contextAlignBottom");
            check(QStringLiteral("最小窗口右键及对齐子菜单可见 %1,%2 ").arg(corner.x()).arg(corner.y())+diagnostic,
                  bothInside);
            for (int i=0;i<2 && menuOpen();++i) key(Qt::Key_Escape,Qt::NoModifier);
        }
        if (metrics) metrics->setProperty("font",normalFont);
        testWindow->resize(oldSize);
        settlePanel();
        backend.command({{"op","group"}});
        backend.command({{"op","select"},{"clear",true}});
        drag(Qt::RightButton,secondPoint,secondPoint);
        check("右键未选编组图形选中整组",menuOpen() && backend.selectedCount()==2);
        key(Qt::Key_Escape,Qt::NoModifier);
        const auto blank = viewport->mapToScene(QPointF(44,255));
        drag(Qt::RightButton,blank,blank);
        check("右键空白打开画布菜单并保留选区",menuOpen() && backend.selectedCount()==2);
        key(Qt::Key_Escape,Qt::NoModifier);
    }
    auto *projectMenu = root->findChild<QObject *>("projectMenu");
    auto *projectPrompt = root->findChild<QObject *>("projectChangePrompt");
    auto *projectPrefs = root->findChild<QObject *>("tracePreferences");
    const auto priorRecent = projectPrefs->property("recentProjects");
    const auto projectVisible = [&] { return projectMenu && projectMenu->property("visible").toBool(); };
    const auto promptVisible = [&] { return projectPrompt && projectPrompt->property("visible").toBool(); };
    const auto showProjectMenu = [&] {
        QMetaObject::invokeMethod(root,"showProjectMenu");
        QCoreApplication::processEvents();
    };
    const auto openFlyout = [&](const QString &name) {
        auto *item=findVisualItem(findVisualItem,testWindow->contentItem(),name);
        if (!item || !item->isVisible() || !item->isEnabled()) return false;
        const auto center=item->mapToScene({item->width()/2,item->height()/2});
        QMouseEvent hover(QEvent::MouseMove,center,testWindow->mapToGlobal(center.toPoint()),
                          Qt::NoButton,Qt::NoButton,Qt::NoModifier);
        QCoreApplication::sendEvent(testWindow,&hover);
        drag(Qt::LeftButton,center,center);
        QEventLoop submenuWait;
        QTimer::singleShot(300,&submenuWait,&QEventLoop::quit);
        submenuWait.exec();
        return true;
    };
    backend.command({{"op","new"}});
    const auto projectPath=scratch.filePath("menu-project.trace");
    backend.command({{"op","add"},{"type","rect"},{"w",40},{"h",30}});
    const bool projectSaved=backend.saveFile(QUrl::fromLocalFile(projectPath));
    backend.command({{"op","add"},{"type","ellipse"},{"w",25},{"h",30}});
    showProjectMenu();
    check("项目菜单显示未保存状态",projectVisible() &&
          projectMenu->property("projectStatus").toString()==QStringLiteral("有未保存的修改"));
    check("新建工程先询问如何处理修改",clickItem("projectNew") && promptVisible());
    check("取消新建保留当前工程",clickItem("dialogCancel") && !promptVisible() &&
          backend.itemCount()==2 && backend.dirty());
    showProjectMenu();
    clickItem("projectNew");
    const bool choseSave=clickItem("dialogConfirm");
    check("保存并继续成功后才新建",projectSaved && choseSave && !promptVisible() && backend.itemCount()==0);
    const auto history=projectPrefs->property("recentProjects").toString();
    check("成功保存写入最近工程",history.contains("menu-project.trace"));
    showProjectMenu();
    check("最近工程可打开已保存内容",openFlyout("projectRecentEntry") && clickItem("projectRecent-0") &&
          !projectVisible() && backend.itemCount()==2 &&
          backend.currentFile()==QUrl::fromLocalFile(projectPath));
    showProjectMenu();
    const bool exampleFlyout = openFlyout("projectExamplesEntry");
    auto *exampleMenu = projectMenu->findChild<QObject *>("projectExamples");
    const bool exampleMenuOpen = exampleMenu && exampleMenu->property("visible").toBool();
    const int exampleMenuCount = exampleMenu ? exampleMenu->property("count").toInt() : -1;
    const bool exampleClicked = clickItem("projectExample-0");
    const bool exampleOk = exampleFlyout && exampleClicked && !projectVisible() &&
                           backend.itemCount()>0 && backend.currentFile().isEmpty() && !backend.dirty();
    results.append(QVariantMap{{"name","示例可从子菜单打开且需要另存"},{"ok",exampleOk},
                              {"detail",QString("flyout=%1 click=%2 visible=%3 panel=%4 items=%5 hasFile=%6 dirty=%7 subOpen=%8 entries=%9")
                                  .arg(exampleFlyout).arg(exampleClicked).arg(projectVisible())
                                  .arg(root->property("openPanel").toString()).arg(backend.itemCount())
                                  .arg(!backend.currentFile().isEmpty()).arg(backend.dirty()).arg(exampleMenuOpen).arg(exampleMenuCount)}});
    if (projectVisible()) root->setProperty("openPanel",QString());
    showProjectMenu();
    const bool exportClicked = clickItem("projectExport");
    results.append(QVariantMap{{"name","项目菜单可打开导出"},
                              {"ok",exportClicked && root->property("openPanel").toString()=="export"},
                              {"detail",QString("click=%1 panel=%2").arg(exportClicked).arg(root->property("openPanel").toString())}});
    key(Qt::Key_Escape,Qt::NoModifier);
    showProjectMenu();
    check("项目菜单可打开设置",clickItem("projectSettings") &&
          root->property("settingsOpen").toBool());
    key(Qt::Key_Escape,Qt::NoModifier);

    const auto folder=scratch.filePath("save-failure");
    QDir().mkpath(folder);
    const auto failingPath=QUrl::fromLocalFile(folder+"/project.trace");
    if (backend.saveFile(failingPath) && QFile::remove(failingPath.toLocalFile()) &&
        QDir().mkdir(failingPath.toLocalFile())) {
        backend.command({{"op","add"},{"type","rect"},{"w",20},{"h",20}});
        const int countBeforeFailedSave=backend.itemCount();
        showProjectMenu();
        clickItem("projectNew");
        check("保存失败保留当前工程",clickItem("dialogConfirm") &&
              backend.currentFile()==failingPath && backend.itemCount()==countBeforeFailedSave && backend.dirty());
        showProjectMenu();
        clickItem("projectNew");
        check("不保存可继续切换",clickItem("dialogAlternate") && !promptVisible() &&
              backend.itemCount()==0 && backend.currentFile().isEmpty());
    } else {
        check("构造保存失败路径",false);
    }
    const QPointF blankCanvas(80,570);
    const auto clickOutside = [&] { drag(Qt::LeftButton,blankCanvas,blankCanvas); };
    key(Qt::Key_T,Qt::NoModifier);
    for (const auto &panel : {"export","search"}) {
        root->setProperty("openPanel",QString::fromLatin1(panel));
        QCoreApplication::processEvents();
        clickOutside();
        check(QStringLiteral("外部点击收起浮层 %1 并消费点击").arg(QString::fromLatin1(panel)),
              root->property("openPanel").toString().isEmpty() && backend.itemCount()==0 &&
              root->property("currentTool").toString()=="text");
    }
    clickOutside();
    const bool openedText=root->property("openPanel").toString()=="text";
    clickOutside();
    check("外部点击取消插入图注",openedText && root->property("openPanel").toString().isEmpty() &&
          backend.itemCount()==0);

    key(Qt::Key_T,Qt::NoModifier);
    showProjectMenu();
    const bool openedSubmenu=openFlyout("projectExamplesEntry") &&
                              exampleMenu && exampleMenu->property("visible").toBool();
    clickOutside();
    check("外部点击收起工程菜单及子菜单",openedSubmenu && !projectVisible() &&
          !exampleMenu->property("visible").toBool() && root->property("openPanel").toString().isEmpty());
    const bool openedBoardMenu=clickItem("boardSwitcher") && boardMenu->property("visible").toBool();
    clickOutside();
    check("外部点击收起画板菜单",openedBoardMenu && !boardMenu->property("visible").toBool() &&
          root->property("openPanel").toString().isEmpty());
    key(Qt::Key_Comma,Qt::ControlModifier);
    const bool openedSettings=root->property("settingsOpen").toBool();
    drag(Qt::LeftButton,QPointF(70,200),QPointF(70,200));
    check("外部点击收起设置",openedSettings && !root->property("settingsOpen").toBool() &&
          root->property("openPanel").toString().isEmpty());

    backend.command({{"op","add"},{"type","rect"},{"w",20},{"h",20}});
    showProjectMenu();
    clickItem("projectNew");
    const bool openedConfirmation=promptVisible();
    drag(Qt::LeftButton,QPointF(70,200),QPointF(70,200));
    check("外部点击取消确认并保留工程",openedConfirmation && !promptVisible() &&
          backend.itemCount()==1 && backend.dirty());

    auto *deletePrompt = root->findChild<QObject *>("deletePrompt");
    const auto deletionVisible = [&] { return deletePrompt && deletePrompt->property("visible").toBool(); };
    check("点击删除工程先弹出确认",clickItem("deleteProjectButton") && deletionVisible() &&
          deletePrompt->property("boardIndex").toInt()==-1);
    check("取消删除保留未保存工程",clickItem("dialogCancel") && !deletionVisible() && backend.itemCount()==1);

    backend.addBoard();
    backend.command({{"op","add"},{"type","ellipse"},{"w",25},{"h",35}});
    check("点击删除画板先弹出确认",clickItem("deleteBoardButton") && deletionVisible() &&
          deletePrompt->property("boardIndex").toInt()==1);
    check("取消删除画板保留内容",clickItem("dialogCancel") && backend.boardCount()==2 &&
          backend.activeBoard()==1 && backend.itemCount()==1);
    clickItem("deleteBoardButton");
    check("删除当前画板后切到相邻画板",clickItem("dialogConfirm") && backend.boardCount()==1 &&
          backend.activeBoard()==0 && backend.itemCount()==1 &&
          backend.document().items.first().kind==trace::Kind::Rect);
    clickItem("deleteBoardButton");
    check("删除最后一张画板保留空白画板",clickItem("dialogConfirm") && backend.boardCount()==1 &&
          backend.activeBoard()==0 && backend.itemCount()==0);

    backend.command({{"op","add"},{"type","rect"},{"w",20},{"h",20}});
    clickItem("deleteProjectButton");
    check("确认删除未保存工程并重置草稿",clickItem("dialogConfirm") && backend.currentFile().isEmpty() &&
          backend.itemCount()==0 && backend.restoreDraft() && backend.itemCount()==0);

    backend.command({{"op","add"},{"type","rect"},{"w",20},{"h",20}});
    const auto deletePath = scratch.filePath("Trace-delete-test.trace");
    const auto deleteUrl = QUrl::fromLocalFile(deletePath);
    const bool deleteTestSaved = backend.saveFile(deleteUrl);
    const auto remembered = QJsonArray{deleteUrl.toString(),QUrl::fromLocalFile(projectPath).toString()};
    projectPrefs->setProperty("recentProjects",QString::fromUtf8(QJsonDocument(remembered).toJson(QJsonDocument::Compact)));
    clickItem("deleteProjectButton");
    check("删除已保存工程并移除最近记录",deleteTestSaved && clickItem("dialogConfirm") &&
          !QFileInfo::exists(deletePath) && backend.currentFile().isEmpty() && backend.itemCount()==0 &&
          !projectPrefs->property("recentProjects").toString().contains("Trace-delete-test.trace") &&
          projectPrefs->property("recentProjects").toString().contains("menu-project.trace"));
    projectPrefs->setProperty("recentProjects",priorRecent);
    QMetaObject::invokeMethod(root,"cancelRingProbe");
    const bool pinnedForCurve=clickItem("ringStatus-library") && clickItem(QStringLiteral("ringSubject-常用"));
    const auto curveCenter=root->property("ringCenterProbe").toPointF();
    const auto parentAt=curveCenter+QPointF(114,-37);
    QMouseEvent curveHover(QEvent::MouseMove,parentAt,parentAt,Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QCoreApplication::sendEvent(root,&curveHover);
    QCoreApplication::processEvents();
    QVariant choicePoint;
    QMetaObject::invokeMethod(root,"subChoicePoint",Q_RETURN_ARG(QVariant,choicePoint),
                              Q_ARG(QVariant,QVariant(2)));
    if (choicePoint.isValid()) {
        const auto at = choicePoint.toPointF();
        drag(Qt::LeftButton,at,at);
    }
    check("固定轮盘悬停后点击过点样条",pinnedForCurve && choicePoint.isValid() &&
          root->property("currentTool").toString()=="spline" && root->property("ringOpenedProbe").toBool());
    QMetaObject::invokeMethod(root,"cancelRingProbe");

    if (viewport) {
        const auto renderBoard = [&] {
            QImage frame(QSize(qCeil(viewport->width()),qCeil(viewport->height())),
                         QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            QPainter painter(&frame);
            viewport->paint(&painter);
            painter.end();
            return frame;
        };
        if (auto *settings=root->findChild<QObject *>("tracePreferences")) {
            const auto zoom=root->property("zoomPercent");
            root->setProperty("zoomPercent",100);
            const auto at=[&](double x,double y) {
                return viewport->mapToScene(viewport->viewOrigin()+QPointF(x,y)*viewport->viewScale());
            };
            auto rect=[&](double x,double y) {
                trace::Item item;
                item.kind=trace::Kind::Rect;
                item.pos={x,y};
                item.w=40; item.h=30; item.fill=Qt::blue;
                backend.addDrawnItem(item);
            };
            backend.command({{"op","new"}});
            root->setProperty("currentTool","select");
            rect(-160,-60); rect(0,-60); rect(-80,60);
            const auto lastPos=[&] { return backend.document().items.last().pos; };
            settings->setProperty("guides",true);
            root->setProperty("snapOn",false);
            mouse(QEvent::MouseButtonPress,at(-60,75));
            auto verticalInGap=[&](int x) {
                const auto top=viewport->viewOrigin().toPoint()+QPoint(x-2,-20);
                const QRect strip(top,QSize(5,55));
                const auto visible=renderBoard().copy(strip);
                settings->setProperty("guides",false);
                const auto hidden=renderBoard().copy(strip);
                settings->setProperty("guides",true);
                return visible!=hidden;
            };
            mouse(QEvent::MouseMove,at(-137,75));
            check("移动同宽图形时左右边和中心均显示垂直参考线",
                  verticalInGap(-160) && verticalInGap(-140) && verticalInGap(-120));
            mouse(QEvent::MouseMove,at(-57,-42));
            const auto guided=renderBoard();
            settings->setProperty("guides",false);
            check("参考线独立显示，关闭吸附保持自由移动",guided!=renderBoard() && lastPos()==QPointF(-77,-57));
            mouse(QEvent::MouseButtonRelease,at(-57,-42));
            root->setProperty("snapOn",true);
            drag(Qt::LeftButton,at(-57,-42),at(-62,-49));
            check("吸附等间距与顶边，松手保留预览位置",lastPos()==QPointF(-80,-60));
            root->setProperty("currentTool","rect");
            settings->setProperty("guides",true);
            mouse(QEvent::MouseButtonPress,at(-160,50));
            mouse(QEvent::MouseMove,at(-118,82));
            check("等宽吸附同时显示右侧垂直参考线",verticalInGap(-120));
            mouse(QEvent::MouseButtonRelease,at(-118,82));
            drag(Qt::LeftButton,at(70,50),at(113,82));
            const auto size=backend.document().items.last().scenePath().boundingRect().size();
            check("吸附等宽等高",size==QSizeF(40,30));
            backend.command({{"op","new"}});
            root->setProperty("currentTool","line");
            drag(Qt::LeftButton,at(-90,30),at(10,33));
            check("吸附水平角度",backend.itemCount()==1 && backend.document().items.last().points.last().y()==0);
            settings->setProperty("snapGrid",true);
            settings->setProperty("snapPixels",true);
            settings->setProperty("snapTolerance",2);
            root->setProperty("currentTool","rect");
            mouse(QEvent::MouseButtonPress,at(-89,31));
            check("锚点吸附优先于网格与像素",viewport->dragStart()==QPointF(-90,30));
            mouse(QEvent::MouseMove,at(49,43.2));
            check("网格吸附优先，超容差回退像素",viewport->dragCursor()==QPointF(48,43));
            mouse(QEvent::MouseButtonRelease,at(49,43.2));
            settings->setProperty("snapPixels",false);
            settings->setProperty("snapPoints",false);
            root->setProperty("zoomPercent",200);
            root->setProperty("currentTool","line");
            mouse(QEvent::MouseButtonPress,at(65,66));
            check("放大两倍后吸附容差仍按屏幕像素判断",viewport->dragStart()==QPointF(64,66));
            mouse(QEvent::MouseButtonRelease,at(65,66));
            settings->setProperty("snapPoints",true);
            settings->setProperty("snapGrid",false);
            settings->setProperty("snapTolerance",6);
            settings->setProperty("guides",true);
            root->setProperty("snapOn",false);
            root->setProperty("zoomPercent",zoom);
        }
        const QPointF start=viewport->mapToScene(QPointF(215,265));
        const QPointF intermediate=viewport->mapToScene(QPointF(282,308));
        const QPointF end=viewport->mapToScene(QPointF(347,352));
        const QVector<QPair<QString,trace::Kind>> drawingTools{
            {"line",trace::Kind::Path},{"arrow",trace::Kind::Arrow},{"curve",trace::Kind::Curve},
            {"rect",trace::Kind::Rect},{"ellipse",trace::Kind::Ellipse}
        };
        for (const auto &[tool,kind] : drawingTools) {
            backend.command({{"op","new"}});
            root->setProperty("currentTool",tool);
            const QImage emptyFrame=renderBoard();
            mouse(QEvent::MouseButtonPress,start);
            mouse(QEvent::MouseMove,intermediate);
            const QImage firstPreview=renderBoard();
            mouse(QEvent::MouseMove,end);
            const QImage lastPreview=renderBoard();
            const bool live=backend.itemCount()==0 && emptyFrame!=firstPreview && firstPreview!=lastPreview;
            mouse(QEvent::MouseButtonRelease,end);
            key(Qt::Key_Return,Qt::NoModifier);
            backend.command({{"op","select"},{"clear",true}});
            check(QStringLiteral("%1 实时预览与落笔图形一致").arg(tool),live &&
                  backend.itemCount()==1 && backend.document().items.first().kind==kind && lastPreview==renderBoard());
        }

        const QStringList previewSymbols{QStringLiteral("光线"),QStringLiteral("三棱镜")};
        for (const auto &symbol : previewSymbols) {
            backend.command({{"op","new"}});
            viewport->setPendingSymbol(symbol);
            root->setProperty("currentTool","place");
            mouse(QEvent::MouseButtonPress,start);
            mouse(QEvent::MouseMove,intermediate);
            auto *badge=root->findChild<QQuickItem *>("drawingNameBadge");
            const auto named=[&] { return badge && badge->isVisible() && badge->property("name").toString()==symbol; };
            const bool hasName=named();
            const auto movingSymbol=renderBoard();
            mouse(QEvent::MouseMove,end);
            const auto lastPreview=renderBoard();
            const bool live=backend.itemCount()==0 && movingSymbol!=lastPreview;
            mouse(QEvent::MouseButtonRelease,end);
            backend.command({{"op","select"},{"clear",true}});
            check(QStringLiteral("元件 %1 放置预览与落笔一致").arg(symbol),live &&
                  backend.itemCount()==1 && backend.document().items.first().symbol==symbol && lastPreview==renderBoard());
            const bool stillNamed=named();
            key(Qt::Key_Return,Qt::NoModifier);
            check(symbol+" 拖动与连续放置时显示元件名，退出后隐藏",hasName && stillNamed && !badge->isVisible());
        }

        backend.command({{"op","new"}});
        root->setProperty("currentTool","pen");
        mouse(QEvent::MouseButtonPress,start);
        mouse(QEvent::MouseMove,intermediate);
        const auto firstSegment=renderBoard();
        const bool linePainted=firstSegment.pixelColor(248,286).alpha()>0;
        mouse(QEvent::MouseButtonRelease,intermediate);
        drag(Qt::LeftButton,intermediate,end);
        const bool canContinue=backend.itemCount()==0 && viewport->pending().size()==3;
        key(Qt::Key_Return,Qt::NoModifier);
        check("折线实时显示线段并可继续添加顶点",linePainted && canContinue && backend.itemCount()==1 &&
              backend.document().items.first().points.size()==3);

        backend.command({{"op","new"}});
        root->setProperty("currentTool","curve");
        drag(Qt::LeftButton,start,start);
        drag(Qt::LeftButton,intermediate,intermediate);
        mouse(QEvent::MouseButtonPress,intermediate);
        const auto curveBefore=renderBoard();
        mouse(QEvent::MouseMove,end);
        const auto curveDuring=renderBoard();
        check("曲线拖动实时预览终点",curveBefore!=curveDuring && backend.itemCount()==0);
        QHoverEvent incidental(QEvent::HoverMove,QPointF(282,308),QPointF(282,308),QPointF(282,308));
        QCoreApplication::sendEvent(viewport,&incidental);
        check("抓取期间悬停事件不能改变曲线预览",curveDuring==renderBoard());
        mouse(QEvent::MouseButtonRelease,end);
        check("曲线松手保留逐点控制",backend.itemCount()==0 && viewport->pending().size()==3);
        key(Qt::Key_Return,Qt::NoModifier);
        const auto expectedControl=viewport->toScene(QPointF(282,308))-viewport->toScene(QPointF(215,265));
        check("曲线提交保留控制向量",backend.itemCount()==1 && !backend.document().items.first().edges.isEmpty() &&
              backend.document().items.first().edges.first().c1==expectedControl);

        const auto fourth = viewport->mapToScene(QPointF(395,270));
        const auto fifth = viewport->mapToScene(QPointF(451,350));
        backend.command({{"op","new"}});
        root->setProperty("currentTool","cubic");
        const QPointF secondCubic = start + QPointF(120,0);
        drag(Qt::LeftButton,start,start);
        drag(Qt::LeftButton,secondCubic,secondCubic);
        const auto cubicPreview = renderBoard();
        key(Qt::Key_Return,Qt::NoModifier);
        if (backend.itemCount()==1) {
            const auto &curve = backend.document().items.first();
            const auto path = curve.edgePath(curve.edges.first());
            const bool visiblyCurved = path.boundingRect().height()>2;
            backend.command({{"op","select"},{"clear",true}});
            check("三次贝塞尔单击两点也生成弧线",visiblyCurved && cubicPreview!=renderBoard());
        } else {
            check("三次贝塞尔单击两点也生成弧线",false);
        }

        for (const auto &tool : QStringList{"curve","cubic","spline","arc","pen"}) {
            backend.command({{"op","new"}});
            root->setProperty("currentTool",tool);
            auto *hint=root->findChild<QQuickItem *>("modifierHintText");
            const bool hasHint=hint && hint->isVisible() && hint->property("text").toString().contains("Enter");
            drag(Qt::LeftButton,start,start);
            drag(Qt::LeftButton,intermediate,intermediate);
            drag(Qt::LeftButton,end,end);
            if (tool=="arc" || tool=="curve") drag(Qt::LeftButton,fourth,fourth);
            key(Qt::Key_V,Qt::NoModifier);
            const auto &items=backend.document().items;
            const bool retained=items.size()==1 && (tool=="pen" ? items.first().points.size()==3 :
                items.first().edges.size()==((tool=="arc" || tool=="curve") ? 1 : 2));
            check(tool+" 显示操作提示，切换选择仅保留已绘制段",hasHint && retained &&
                  viewport->tool()=="select" && viewport->pending().isEmpty());
            backend.undo();
            check(tool+" 切换提交可一步撤销",backend.itemCount()==0);
        }
        backend.command({{"op","new"}});
        root->setProperty("currentTool","pen");
        drag(Qt::LeftButton,start,intermediate);
        key(Qt::Key_Escape,Qt::NoModifier);
        check("Esc 仍可放弃未提交的折线",backend.itemCount()==0 && viewport->pending().isEmpty());
        const auto pickZoom=root->property("zoomPercent");
        for (int zoom : {50,100,400}) {
            backend.command({{"op","new"}});
            root->setProperty("zoomPercent",zoom);
            root->setProperty("currentTool","line");
            drag(Qt::LeftButton,start,start+QPointF(160,0));
            key(Qt::Key_Return,Qt::NoModifier);
            const auto atDistance=[&](int dy) {
                return backend.document().hitTest(viewport->toScene(viewport->mapFromScene(start+QPointF(80,dy))),
                                                   4/viewport->viewScale())!=nullptr;
            };
            check(QString("线身点击范围按屏幕像素计算 %1%").arg(zoom),atDistance(15) && atDistance(-15) && !atDistance(18) && !atDistance(-18));
        }
        root->setProperty("zoomPercent",pickZoom);
        const bool previousFine=viewport->fineTune();
        for (const auto &tool : QStringList{"arrow","pen"}) {
            const bool arrow=tool=="arrow";
            backend.command({{"op","new"}});
            viewport->setFineTune(!arrow);
            root->setProperty("currentTool",tool);
            drag(Qt::LeftButton,start,intermediate);
            if (!arrow) drag(Qt::LeftButton,intermediate,end);
            key(Qt::Key_V,Qt::NoModifier);
            const auto nodes=[&]() {
                if (backend.itemCount()!=1) return QPolygonF{};
                auto item=backend.document().items.first();
                item.ensureEdges();
                return item.localToScene().map(QPolygonF(item.nodes));
            };
            const auto before=nodes();
            const auto dest=start-QPointF(28,50);
            mouse(QEvent::MouseButtonPress,start,Qt::LeftButton,arrow ? Qt::ShiftModifier : Qt::NoModifier);
            mouse(QEvent::MouseMove,dest,Qt::LeftButton,arrow ? Qt::ShiftModifier : Qt::NoModifier);
            const auto free=nodes();
            if (!arrow) key(Qt::Key_Shift,Qt::ShiftModifier);
            const auto constrained=nodes();
            mouse(QEvent::MouseButtonRelease,dest,Qt::LeftButton,Qt::ShiftModifier);
            QKeyEvent releaseShift(QEvent::KeyRelease,Qt::Key_Shift,Qt::NoModifier);
            QCoreApplication::sendEvent(root,&releaseShift);
            bool valid=before.size()==(arrow ? 2 : 3) && constrained.size()==before.size() &&
                       constrained==nodes() && (arrow || constrained!=free);
            if (valid) {
                const auto a=before[0]-before[1], b=constrained[0]-before[1];
                valid=qAbs(a.x()*b.y()-a.y()*b.x())<1e-6 && b.manhattanLength()>a.manhattanLength();
                for (int i=1;i<before.size();++i) valid &= before[i]==constrained[i];
            }
            check(arrow ? "粗调按住 Shift 拖箭头起点锁向" : "微调折线拖动中按 Shift 立即锁向且其余节点不动",valid);
        }
        viewport->setFineTune(previousFine);
        const QVector<QPair<QString,trace::CurveForm>> modes{
            {"curve",trace::CurveForm::Quadratic},{"cubic",trace::CurveForm::Cubic},
            {"spline",trace::CurveForm::Spline},{"arc",trace::CurveForm::Arc}
        };
        for (const auto &[tool,form] : modes) {
            backend.command({{"op","new"}});
            root->setProperty("currentTool",tool);
            drag(Qt::LeftButton,start,start);
            drag(Qt::LeftButton,intermediate,intermediate);
            drag(Qt::LeftButton,end,tool=="cubic" ? end+QPointF(18,-14) : end);
            drag(Qt::LeftButton,fourth,fourth);
            drag(Qt::LeftButton,fifth,fifth);
            const bool pending=backend.itemCount()==0;
            drag(Qt::RightButton,fifth,fifth);
            const bool finished=backend.itemCount()==1 && root->property("currentTool").toString()=="select";
            const QString checkName=QStringLiteral("%1 多段绘制、右键提交并可重读").arg(tool);
            if (!finished) {
                check(checkName,false);
                continue;
            }
            const auto &item=backend.document().items.first();
            const auto stored=trace::Item::fromJson(item.toJson());
            const int expected=tool=="curve" || tool=="arc" ? 2 : 4;
            check(checkName,pending && item.edges.size()==expected && stored.edges.first().form==form &&
                  stored.localPath()==item.localPath());
            if (tool=="cubic") {
                const auto id=item.id;
                const QPointF handle=item.localToScene().map(item.edges.at(2).c1)+QPointF(6,9);
                const bool edited=backend.selectPart(id,-1,2) &&
                                  backend.editPart({{"handleEdge",2},{"handle",1},{"x",handle.x()},{"y",handle.y()}});
                const auto *changed=backend.document().find(id);
                check("三次贝塞尔锚点可编辑双切线杆",edited && changed &&
                      changed->localToScene().map(changed->edges.at(2).c1)==handle);
            }
        }
        backend.command({{"op","new"}});
        for (const auto &tool : {"line","arrow","rect","ellipse","place","text"}) {
            root->setProperty("currentTool",QString::fromLatin1(tool));
            drag(Qt::RightButton,start,start);
            check(QStringLiteral("右键退出 %1 工具").arg(QString::fromLatin1(tool)),
                  root->property("currentTool").toString()=="select" && backend.itemCount()==0);
        }

        backend.command({{"op","new"}});
        root->setProperty("currentTool","arrow");
        mouse(QEvent::MouseButtonPress,start);
        mouse(QEvent::MouseMove,end);
        key(Qt::Key_Escape,Qt::NoModifier);
        mouse(QEvent::MouseButtonRelease,end);
        check("取消拖动预览不会落笔",backend.itemCount()==0 && !viewport->dragging());

        const auto math=catalog.value(QStringLiteral("数学")).toStringList();
        check("数学元件环显示 11 种几何图形",math.size()==11 && math==trace::Item::mathShapes() &&
              std::all_of(math.begin(),math.end(),[&](const QString &name) {
                  return !backend.componentPreview(name).value("d").toString().isEmpty();
              }));
        check("点击粗调胶囊切回整体编辑",clickItem("coarseMode") && !viewport->fineTune());
        const auto toWindow=[&](QPointF point) {
            return viewport->mapToScene(viewport->viewOrigin()+point*viewport->viewScale());
        };
        const auto near=[](QPointF a,QPointF b){return QLineF(a,b).length()<0.001;};
        auto placeShape=[&](const QString &name) {
            backend.command({{"op","new"}});
            auto item=trace::Item::mathShape(name);
            item.pos=viewport->toScene({320,275})-item.geometryCenter();
            backend.addDrawnItem(item);
            return backend.document().items.first();
        };
        const auto current=[&]() { return backend.document().items.value(0); };
        const auto square=placeShape(QStringLiteral("标准正方形"));
        const auto origin=square.geometryCenter();
        const auto rod=toWindow(square.geometryHandles().first());
        mouse(QEvent::MouseButtonPress,rod);
        mouse(QEvent::MouseMove,rod+QPointF(18,32));
        const auto liveSquare=current();
        auto *rotationLabel=root->findChild<QQuickItem *>("selectionRotation");
        auto *rotationInput=root->findChild<QQuickItem *>("objectRotationInput");
        auto displayedAngle=[&](double value) {
            return rotationLabel && rotationLabel->isVisible() &&
                   rotationLabel->property("text").toString()==QStringLiteral("∠ %1°").arg(
                       QString::number(QString::number(value,'f',2).toDouble(),'g',8));
        };
        check("控制杆拖动时状态栏实时显示旋转角度",liveSquare.rotationDegrees()<0 &&
              displayedAngle(liveSquare.rotationDegrees()));
        mouse(QEvent::MouseButtonRelease,rod+QPointF(18,32));
        const auto transformedSquare=current();
        check("正方形控制杆实时旋转并保持四边等长",
              near(origin,liveSquare.geometryCenter()) && liveSquare.linear!=QTransform() &&
              !qFuzzyIsNull(liveSquare.linear.m12()) &&
              near(liveSquare.geometryHandles().first(),transformedSquare.geometryHandles().first()) &&
              qAbs(QLineF({},liveSquare.linear.map(QPointF(1,0))).length()-
                   QLineF({},liveSquare.linear.map(QPointF(0,1))).length())<0.001);
        backend.undo();
        check("释放控制杆后一次撤销恢复原始对象",current().linear==square.linear);

        auto stretch=[&](Qt::KeyboardModifiers modifiers,QPointF delta) {
            const auto edge=toWindow(current().selectionBounds().bottomRight())+QPointF(5,5);
            mouse(QEvent::MouseButtonPress,edge,Qt::LeftButton,modifiers);
            mouse(QEvent::MouseMove,edge+delta,Qt::LeftButton,modifiers);
            mouse(QEvent::MouseButtonRelease,edge+delta,Qt::LeftButton,modifiers);
            return current();
        };
        const auto rectangle=placeShape(QStringLiteral("普通长方形"));
        const auto stretched=stretch(Qt::NoModifier,{42,16});
        check("矩形外框可自由拉伸",stretched.linear.m11()>1 && stretched.linear.m22()>1 &&
              qAbs(stretched.linear.m11()-stretched.linear.m22())>0.01);
        backend.undo();
        const auto centered=stretch(Qt::ControlModifier,{42,16});
        check("Ctrl 拉伸保持图形几何中心",near(centered.geometryCenter(),rectangle.geometryCenter()) &&
              centered.linear.m11()>1 && qAbs(centered.linear.m11()-centered.linear.m22())>0.01);
        backend.undo();
        const auto proportional=stretch(Qt::ShiftModifier,{42,16});
        const auto pivot=rectangle.scenePath().boundingRect().topLeft();
        const auto movedPivot=proportional.localToScene().map(rectangle.localToScene().inverted().map(pivot));
        check("Shift 以左上角等比缩放",near(movedPivot,pivot) && proportional.linear.m11()>1 &&
              qFuzzyCompare(proportional.linear.m11(),proportional.linear.m22()));
        backend.undo();
        const auto corner=toWindow(current().selectionBounds().bottomRight())+QPointF(5,5);
        const double dx=rectangle.w*0.4*viewport->viewScale();
        const double dy=-rectangle.h*0.4*viewport->viewScale();
        const QPointF beforeCrossing=corner+QPointF(dx,dy-1);
        const QPointF afterCrossing=corner+QPointF(dx,dy+1);
        mouse(QEvent::MouseButtonPress,corner,Qt::LeftButton,Qt::ShiftModifier);
        mouse(QEvent::MouseMove,beforeCrossing,Qt::LeftButton,Qt::ShiftModifier);
        const auto beforeScale=current().linear;
        mouse(QEvent::MouseMove,afterCrossing,Qt::LeftButton,Qt::ShiftModifier);
        const auto afterScale=current().linear;
        mouse(QEvent::MouseButtonRelease,afterCrossing,Qt::LeftButton,Qt::ShiftModifier);
        check("Shift 拖右下角跨过横纵缩放临界位置时保持连续",
              !beforeScale.isIdentity() && !afterScale.isIdentity() &&
              qAbs(beforeScale.m11()-afterScale.m11())<0.03 &&
              qFuzzyCompare(afterScale.m11(),afterScale.m22()) &&
              current().linear==afterScale);
        backend.undo();
        const auto both=stretch(Qt::ControlModifier|Qt::ShiftModifier,{42,16});
        check("Ctrl+Shift 围绕几何中心等比缩放",near(both.geometryCenter(),rectangle.geometryCenter()) &&
              both.linear.m11()>1 && qFuzzyCompare(both.linear.m11(),both.linear.m22()));
        const auto stretchedForRotation=stretch(Qt::NoModifier,{30,10});
        const bool inputFocused=rotationInput && clickItem("objectRotationInput") &&
                                rotationInput->hasActiveFocus();
        if (inputFocused) {
            rotationInput->setProperty("text",QStringLiteral("405.5"));
            key(Qt::Key_Return,Qt::NoModifier);
        }
        const auto rotated=current();
        const auto localX=rotated.localToScene().map(QPointF(1,0))-rotated.pos;
        const auto axisLengths=[](const trace::Item &item) {
            return QPointF(QLineF({},item.linear.map(QPointF(1,0))).length(),
                           QLineF({},item.linear.map(QPointF(0,1))).length());
        };
        check("属性编辑角度以逆时针为正，并连续显示归一化后的值",
              inputFocused && displayedAngle(45.5) && localX.x()>0 && localX.y()<0 &&
              rotationInput->property("text").toString()=="45.50");
        check("输入角度保持中心和两轴尺寸，保存重读保留角度",
              near(rotated.geometryCenter(),stretchedForRotation.geometryCenter()) &&
              near(axisLengths(rotated),axisLengths(stretchedForRotation)) &&
              qAbs(trace::Item::fromJson(rotated.toJson()).rotationDegrees()-45.5)<0.001);
        const bool invalidRotation=!backend.command({{"op","update"},{"id",rotated.id},{"rotation","invalid"}})
                                     .value("ok").toBool();
        check("拒绝无效旋转角度且保留图形",invalidRotation && current().toJson()==rotated.toJson());
        backend.undo();
        check("编辑角度可一步撤销",current().linear==stretchedForRotation.linear);
        auto *objectProperties=root->findChild<QQuickItem *>("objectPropertiesPanel");
        const bool editInside=objectProperties && rotationInput && clickItem("objectRotationInput") &&
                              rotationInput->hasActiveFocus();
        if (editInside) {
            rotationInput->setProperty("text",QStringLiteral("24"));
            const auto blank=objectProperties->mapToScene({objectProperties->width()/2,2});
            drag(Qt::LeftButton,blank,blank);
        }
        check("点击属性内容区空白提交旋转角度并退出输入",
              editInside && !rotationInput->hasActiveFocus() && backend.hasSelection() &&
              qAbs(current().rotationDegrees()-24)<0.001);
        if (editInside && qAbs(current().rotationDegrees()-24)<0.001) backend.undo();
        auto *inspector=root->findChild<QQuickItem *>("inspectorPanel");
        const bool editForLowerBlank=inspector && objectProperties && rotationInput &&
              clickItem("objectRotationInput") && rotationInput->hasActiveFocus();
        if (editForLowerBlank) {
            rotationInput->setProperty("text",QStringLiteral("27"));
            const auto blank=inspector->mapToScene({inspector->width()/2,inspector->height()-8});
            drag(Qt::LeftButton,blank,blank);
        }
        check("点击属性栏底部大块空白提交角度并退出编辑",
              editForLowerBlank && !rotationInput->hasActiveFocus() && backend.hasSelection() &&
              qAbs(current().rotationDegrees()-27)<0.001);
        if (editForLowerBlank && qAbs(current().rotationDegrees()-27)<0.001) backend.undo();
        auto *xInput=root->findChild<QQuickItem *>("objectXInput");
        const bool editForTransfer=xInput && rotationInput && clickItem("objectRotationInput") &&
                                   rotationInput->hasActiveFocus();
        if (editForTransfer) {
            rotationInput->setProperty("text",QStringLiteral("29"));
            clickItem("objectXInput");
        }
        check("点击另一个输入框提交旧值并将焦点移到新输入框",
              editForTransfer && xInput->hasActiveFocus() && !rotationInput->hasActiveFocus() &&
              qAbs(current().rotationDegrees()-29)<0.001);
        if (editForTransfer && qAbs(current().rotationDegrees()-29)<0.001) backend.undo();
        const bool editForBlur=rotationInput && clickItem("objectRotationInput") && rotationInput->hasActiveFocus();
        if (editForBlur) {
            rotationInput->setProperty("text",QStringLiteral("30"));
            drag(Qt::LeftButton,{150,260},{150,260});
        }
        check("点击画布空白提交属性并退出输入",editForBlur && !rotationInput->hasActiveFocus() &&
              !backend.hasSelection() && qAbs(current().rotationDegrees()-30)<0.001);
        if (editForBlur) backend.undo();
        backend.command({{"op","select"},{"id",stretchedForRotation.id}});
        auto *modifierHint=root->findChild<QQuickItem *>("modifierHint");
        auto *modifierHintText=root->findChild<QQuickItem *>("modifierHintText");
        auto *toastText=root->findChild<QQuickItem *>("operationToastText");
        auto releaseModifier=[&](Qt::Key modifier) {
            QKeyEvent release(QEvent::KeyRelease,modifier,Qt::NoModifier);
            QCoreApplication::sendEvent(root,&release);
        };
        key(Qt::Key_Shift,Qt::ShiftModifier);
        check("按住 Shift 时右下角显示当前操作提示",modifierHint && modifierHint->isVisible() &&
              modifierHintText && modifierHintText->property("text").toString().contains("等比"));
        releaseModifier(Qt::Key_Shift);
        check("松开 Shift 时收起右下角提示",modifierHint && !modifierHint->isVisible());
        clickItem("coarseMode");
        key(Qt::Key_Tab,Qt::NoModifier);
        check("Tab 切换分段微调时显示当前模式",viewport->fineTune() && toastText && toastText->isVisible() &&
              toastText->property("text").toString()=="分段微调模式");
        key(Qt::Key_Tab,Qt::NoModifier);
        check("Tab 切回粗调时更新模式提示",!viewport->fineTune() && toastText &&
              toastText->property("text").toString()=="通用粗调模式");
        key(Qt::Key_Alt,Qt::AltModifier);
        const auto beforeWheel=current();
        const auto previousZoom=root->property("zoomPercent");
        const auto previousPan=root->property("panY");
        auto altWheel=[&](QPoint angle, QPoint pixels=QPoint()) {
            QWheelEvent event(start,start,pixels,angle,Qt::NoButton,Qt::AltModifier,
                              Qt::NoScrollPhase,false);
            QCoreApplication::sendEvent(root,&event);
            QCoreApplication::processEvents();
        };
        const bool altHint=modifierHint && modifierHint->isVisible() && modifierHintText &&
                           modifierHintText->property("text").toString().contains("旋转");
        check("按住 Alt 时显示滚轮旋转提示",altHint);
        altWheel({120,0});
        check("Windows 横向 Alt 滚轮事件正向旋转 15° 且保持中心和视图",
              qAbs(current().rotationDegrees()-beforeWheel.rotationDegrees()-15)<0.001 &&
              near(current().geometryCenter(),beforeWheel.geometryCenter()) &&
              root->property("zoomPercent")==previousZoom && root->property("panY")==previousPan);
        altWheel({-120,0});
        check("Windows 横向 Alt 滚轮事件反向旋转 15°",qAbs(current().rotationDegrees()-beforeWheel.rotationDegrees())<0.001);
        backend.undo();
        check("撤销恢复上一次滚轮旋转角度",qAbs(current().rotationDegrees()-beforeWheel.rotationDegrees()-15)<0.001);
        altWheel({0,-120});
        check("Alt 纵向滚轮事件仍可旋转",qAbs(current().rotationDegrees()-beforeWheel.rotationDegrees())<0.001);
        altWheel({}, {8,0});
        check("Alt 横向像素增量可旋转",qAbs(current().rotationDegrees()-beforeWheel.rotationDegrees()-2)<0.001);
        releaseModifier(Qt::Key_Alt);
        const auto circle=placeShape(QStringLiteral("标准圆形"));
        const auto stretchedCircle=stretch(Qt::NoModifier,{40,15});
        check("标准圆自由拖框仍保持圆形",stretchedCircle.linear.m11()>1 &&
              qFuzzyCompare(stretchedCircle.linear.m11(),stretchedCircle.linear.m22()));
        backend.undo();
        const auto radiusGrip=toWindow(circle.geometryHandles().first());
        drag(Qt::LeftButton,radiusGrip,radiusGrip+QPointF(30,0));
        check("圆形控制杆只改变半径",near(current().geometryCenter(),circle.geometryCenter()) &&
              current().linear.m11()>1 && qFuzzyIsNull(current().linear.m12()));
        auto ellipse=placeShape(QStringLiteral("标准圆形"));
        ellipse.shape.clear();
        ellipse.h=58;
        backend.command({{"op","new"}});
        ellipse.id.clear();
        backend.addDrawnItem(ellipse);
        const auto handles=ellipse.geometryHandles();
        if (handles.size()==2) {
            const auto axis=toWindow(handles.first());
            drag(Qt::LeftButton,axis,axis+QPointF(32,5));
        }
        check("椭圆控制杆独立调整一个轴",handles.size()==2 && current().linear.m11()>1 &&
              qFuzzyCompare(current().linear.m22(),1.) && near(current().geometryCenter(),ellipse.geometryCenter()));

        const auto outlineBox=placeShape(QStringLiteral("普通长方形"));
        backend.selectPart(outlineBox.id,0);
        backend.editPart({{"width",9}});
        backend.clearPartSelection();
        const bool editedStroke=backend.editObjectStroke({{"width",4},{"pattern","dash"},{"stroke","#334455"},{"opacity",0.7}});
        const auto styled=current();
        check("粗调描边同步全部边且覆盖局部样式",editedStroke && styled.width==4 &&
              styled.stroke==QColor("#334455") && styled.lineStyle.value("pattern")=="dash" &&
              styled.edges.size()==4 && std::none_of(styled.edges.cbegin(),styled.edges.cend(),
                                                      [](const trace::Edge &edge){ return edge.style.contains("width"); }));
        auto visual=[&](const QString &name) {
            return findVisualItem(findVisualItem,testWindow->contentItem(),name);
        };
        auto midpoint=[](QQuickItem *item) { return item->mapToScene({item->width()/2,item->height()/2}); };
        auto holdMouse=[&](QPointF point) {
            mouse(QEvent::MouseButtonPress,point);
            QEventLoop wait;
            QTimer::singleShot(385,&wait,&QEventLoop::quit);
            wait.exec();
        };
        if (!root->property("inspectorOpen").toBool()) clickItem("toggleInspector");
        const auto beforeNumberDrag=current();
        if (auto *widthField=visual("objectWidthInput");widthField && widthField->isVisible()) {
            const auto point=midpoint(widthField);
            holdMouse(point);
            mouse(QEvent::MouseMove,point-QPointF(0,28));
            const auto firstWidth=current().w;
            mouse(QEvent::MouseMove,point-QPointF(0,52));
            const auto secondWidth=current().w;
            check("长按数值框上拖时宽度和画布实时更新",
                  firstWidth>beforeNumberDrag.w && secondWidth>firstWidth &&
                  qAbs(widthField->property("text").toString().toDouble()-secondWidth)<0.051);
            mouse(QEvent::MouseButtonRelease,point-QPointF(0,52));
            backend.undo();
            check("一次数值拖动只产生一步撤销",current().toJson()==beforeNumberDrag.toJson());
        } else check("长按数值框上拖时宽度和画布实时更新",false);

        if (auto *selector=visual("propertyStrokeSelector");selector && selector->isVisible()) {
            const auto point=midpoint(selector);
            drag(Qt::LeftButton,point,point);
            QCoreApplication::processEvents();
        }
        auto *widthSlider=visual("strokeWidthSlider");
        auto *popupWidth=visual("strokeWidthInput");
        auto *sidebarWidth=visual("objectStrokeWidthInput");
        const auto widthBeforeSlider=current().width;
        if (widthSlider && widthSlider->isVisible() && popupWidth && sidebarWidth) {
            const auto point=widthSlider->mapToScene({widthSlider->width()*.38,widthSlider->height()/2});
            mouse(QEvent::MouseButtonPress,point);
            mouse(QEvent::MouseMove,point+QPointF(55,0));
            const auto first=current().width;
            mouse(QEvent::MouseMove,point+QPointF(100,0));
            const auto second=current().width;
            check("线宽滑条松手前同步弹窗、侧栏和图形",
                  first>widthBeforeSlider && second>first &&
                  popupWidth->property("text")==sidebarWidth->property("text") &&
                  qAbs(popupWidth->property("text").toString().toDouble()-second*.75)<.011);
            mouse(QEvent::MouseButtonRelease,point+QPointF(100,0));
            key(Qt::Key_Escape,Qt::NoModifier);
            backend.undo();
            check("线宽滑条拖动可一步撤销",qAbs(current().width-widthBeforeSlider)<.001);
        } else check("线宽滑条松手前同步弹窗、侧栏和图形",false);

        backend.selectPart(outlineBox.id,0);
        backend.editPart({{"stroke","#ff0000"},{"width",7},{"opacity",0.35},{"pattern","dot"}});
        backend.clearPartSelection();
        // Editing one edge removes the rectangle radius row. Resolve its new layout
        // before looking up the swatch's screen coordinates.
        QCoreApplication::processEvents();
        if (auto *swatch=visual("propertyStrokeColor")) {
            swatch->parentItem()->parentItem()->ensurePolished();
            swatch->parentItem()->ensurePolished();
        }
        const auto colorBefore=current().toJson();
        const auto edgeBefore=current().edges.at(0).style;
        const bool chose=clickItem("propertyStrokeColor") && clickItem("pickerSwatch-3") && clickItem("pickerApply");
        auto remaining=edgeBefore;
        remaining.remove("stroke");
        check("整图选色只统一颜色，保留单边透明度、线宽和线型",chose &&
              current().stroke==QColor("#297B9C") && current().edges.at(0).style==remaining);
        if (chose) backend.undo();
        else key(Qt::Key_Escape,Qt::NoModifier);
        check("撤销整图选色还原全部边",current().toJson()==colorBefore);
        if (clickItem("propertyStrokeColor")) {
            auto *alpha=visual("colorOpacitySlider");
            if (alpha && alpha->isVisible()) {
                const auto point=alpha->mapToScene({alpha->width()*.25,alpha->height()/2});
                mouse(QEvent::MouseButtonPress,point);
                mouse(QEvent::MouseMove,point+QPointF(40,0));
                auto alphaRemaining=edgeBefore;
                alphaRemaining.remove("opacity");
                check("整图不透明度预览保留单边颜色",current().edges.at(0).style==alphaRemaining);
                check("调色器不透明度滑条在松手前作用于画布",current().lineStyle.value("opacity").toDouble()>0 &&
                      current().lineStyle.value("opacity").toDouble()<.65);
                mouse(QEvent::MouseButtonRelease,point+QPointF(40,0));
                key(Qt::Key_Escape,Qt::NoModifier);
                check("关闭调色器可取消画布预览",current().toJson()==colorBefore);
            } else check("调色器不透明度滑条在松手前作用于画布",false);
        } else check("调色器不透明度滑条在松手前作用于画布",false);
        const auto updated=backend.command({{"op","update"},{"id",outlineBox.id},{"stroke","#123456"}});
        check("update 与整体描边共享颜色覆盖规则",updated.value("ok").toBool() &&
              current().stroke==QColor("#123456") && current().edges.at(0).style==remaining);
        backend.undo();
        const QPoint centerPixel=(viewport->viewOrigin()+current().geometryCenter()*viewport->viewScale()).toPoint();
        const auto selectedFrame=renderBoard();
        backend.command({{"op","select"},{"clear",true}});
        const auto clearedFrame=renderBoard();
        check("只有选中的图形显示红色几何中心",selectedFrame.valid(centerPixel) &&
              selectedFrame.pixelColor(centerPixel)==QColor("#D3262E") &&
              clearedFrame.pixelColor(centerPixel)!=QColor("#D3262E"));
        check("点击微调胶囊可恢复锚点模式",clickItem("fineMode") && viewport->fineTune());
        key(Qt::Key_Tab,Qt::NoModifier);
        check("Tab 从微调返回粗调",!viewport->fineTune());

        backend.command({{"op","new"}});
        for (const auto &[name,offset] : {QPair{QStringLiteral("标准圆形"),QPointF(125,325)},
                                          QPair{QStringLiteral("标准圆形"),QPointF(290,185)},
                                          QPair{QStringLiteral("普通长方形"),QPointF(365,300)}}) {
            auto item=trace::Item::mathShape(name);
            item.pos=viewport->toScene(offset);
            backend.addDrawnItem(item);
        }
        backend.command({{"op","select"},{"ids",QStringList{
            backend.document().items.at(0).id,backend.document().items.at(1).id,
            backend.document().items.at(2).id}}});
        const auto beforeMixed=backend.document().selectionBounds();
        const auto &mixedItems=backend.document().items;
        const auto edge=toWindow(QPointF(beforeMixed.right(),beforeMixed.center().y()))+QPointF(5,0);
        const QPointF displacement(70,0);
        mouse(QEvent::MouseButtonPress,edge);
        mouse(QEvent::MouseMove,edge+displacement);
        const auto liveMixed=backend.document().selectionBounds();
        mouse(QEvent::MouseButtonRelease,edge+displacement);
        const auto afterMixed=backend.document().selectionBounds();
        check("混合多选的外框可单独横向拉伸，固定对侧并实时预览",
              qAbs(afterMixed.width()-beforeMixed.width()-70/viewport->viewScale())<2 &&
              qAbs(afterMixed.left()-beforeMixed.left())<0.01 &&
              qAbs(afterMixed.height()-beforeMixed.height())<0.01 && afterMixed==liveMixed &&
              mixedItems.at(2).linear.m11()>1 && qFuzzyCompare(mixedItems.at(2).linear.m22(),1.));
        check("多选自由拉伸时标准圆仍是圆",mixedItems.at(0).linear.isIdentity() &&
              mixedItems.at(1).linear.isIdentity());
        backend.undo();
        check("多选自由拉伸可一步撤销",backend.document().selectionBounds()==beforeMixed);
        mouse(QEvent::MouseButtonPress,edge,Qt::LeftButton,Qt::ShiftModifier);
        mouse(QEvent::MouseMove,edge+displacement,Qt::LeftButton,Qt::ShiftModifier);
        mouse(QEvent::MouseButtonRelease,edge+displacement,Qt::LeftButton,Qt::ShiftModifier);
        const auto withShift=mixedItems.at(2).linear;
        check("按住 Shift 拖动混合多选外框仍整体等比",
              withShift.m11()>1 && qFuzzyCompare(withShift.m11(),withShift.m22()) &&
              withShift==mixedItems.at(0).linear && withShift==mixedItems.at(1).linear);

        backend.command({{"op","new"}});
        const bool pinnedMath=clickItem("ringStatus-library") && clickItem("ringSubject-数学");
        const auto wheelAt=root->property("ringCenterProbe").toPointF()+QPointF(110,0);
        QWheelEvent reverseMath(wheelAt,wheelAt,QPoint(),QPoint(0,-120),Qt::NoButton,Qt::NoModifier,
                                Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(root,&reverseMath);
        QEventLoop mathScroll;
        QTimer::singleShot(300,&mathScroll,&QEventLoop::quit);
        mathScroll.exec();
        key(Qt::Key_6,Qt::NoModifier);
        key(Qt::Key_Return,Qt::NoModifier);
        auto *polygonPrompt=root->findChild<QObject *>("polygonPrompt");
        auto *sideInput=root->findChild<QObject *>("polygonSidesInput");
        const bool prompted=pinnedMath && polygonPrompt && polygonPrompt->property("visible").toBool() && sideInput;
        if (prompted) {
            sideInput->setProperty("value",7);
            QMetaObject::invokeMethod(polygonPrompt,"accept");
            QMetaObject::invokeMethod(root,"cancelRingProbe");
            drag(Qt::LeftButton,start,start);
            key(Qt::Key_Return,Qt::NoModifier);
        }
        const auto polygon=current();
        check("数学环正多边形先询问边数再放置",prompted && polygon.sides==7 && polygon.points.size()==8);
        check("放置图形后侧栏保持收起", !root->property("inspectorOpen").toBool());
        clickItem("toggleInspector");
        const auto *polygonField=root->findChild<QQuickItem *>("polygonSidesProperty");
        const bool fieldShown=polygonField && polygonField->isVisible() && polygonField->property("value").toInt()==7;
        const bool rejectedSides=!backend.command({{"op","update"},{"id",polygon.id},{"sides",2}}).value("ok").toBool();
        const bool editedSides=backend.command({{"op","update"},{"id",polygon.id},{"sides",9}}).value("ok").toBool();
        check("属性可重设正多边形边数且拒绝无效输入",fieldShown && rejectedSides && editedSides &&
              current().sides==9 && near(current().geometryCenter(),polygon.geometryCenter()));
        const auto path=scratch.filePath("math-transform.trace");
        const bool saved=backend.saveTo(path);
        const auto polygonTransform=stretch(Qt::ControlModifier,{28,19});
        const bool reopened=saved && backend.saveTo(path) && backend.openFrom(path);
        check("工程保存并重载正多边形参数与仿射变换",reopened && current().sides==9 &&
              current().linear==polygonTransform.linear && !current().linear.isIdentity());

        backend.command({{"op","new"}});
        check("画板绘制区域铺满窗口",viewport->mapToScene(QPointF())==QPointF() &&
              viewport->size()==testWindow->size());
        if (!root->property("inspectorOpen").toBool()) clickItem("toggleInspector");
        const auto camera=viewport->viewOrigin();
        const auto scaleBeforeSidebar=viewport->viewScale();
        check("侧栏可以收起，画布坐标和缩放保持不变",clickItem("toggleInspector") &&
              !root->property("inspectorOpen").toBool() && viewport->viewOrigin()==camera &&
              viewport->viewScale()==scaleBeforeSidebar);
        const auto right=QPointF(viewport->width()-150,viewport->height()-78);
        root->setProperty("currentTool","rect");
        drag(Qt::LeftButton,right,right+QPointF(50,25));
        key(Qt::Key_Return,Qt::NoModifier);
        check("旧属性栏右侧及下方的画布区域可以绘制",backend.itemCount()==1 &&
              current().pos==viewport->toScene(right));

        backend.command({{"op","new"}});
        const auto addLayer=[&](int x, const char *type) {
            return backend.command({{"op","add"},{"type",QString::fromLatin1(type)},{"x",x},
                {"y",-32},{"w",48},{"h",28}}).value("id").toString();
        };
        const auto back=addLayer(-200,"rect");
        const auto middle=addLayer(-100,"ellipse");
        const auto front=addLayer(0,"rect");
        const auto hit = toWindow(backend.document().find(middle)->geometryCenter());
        drag(Qt::LeftButton,hit,hit);
        check("直接点击画布图形展开侧栏", root->property("inspectorOpen").toBool());
        drag(Qt::LeftButton,QPointF(105,260),QPointF(105,260));
        check("单击空白收起侧栏并清除选择", !root->property("inspectorOpen").toBool() && !backend.hasSelection());
        const auto ui=[&](const QString &name) {
            return findVisualItem(findVisualItem,testWindow->contentItem(),name);
        };
        const auto rowProperty=[&](const QString &id,const QString &field) -> QVariant {
            for (const auto &entry:backend.layerList()) {
                const auto data=entry.toMap();
                if (data.value("id").toString()==id) return data.value(field);
            }
            return {};
        };
        const auto sceneItemCenter=[](QQuickItem *item) { return item->mapToScene({item->width()/2,item->height()/2}); };
        check("展开侧栏并显示最前图层，列表与画布叠放一致",
            clickItem("toggleInspector") && clickItem("inspectorTab-layers") &&
            backend.layerList().first().toMap().value("id").toString()==front);
        QEventLoop layersReady;
        QTimer::singleShot(65,&layersReady,&QEventLoop::quit);
        layersReady.exec();
        if (auto *layerTree=ui("layerTree")) QMetaObject::invokeMethod(layerTree,"forceLayout");
        QString nameSpot;
        const auto nameObject=[](const QString &id) { return QStringLiteral("layerName-")+id; };
        if (auto *name=ui(nameObject(front))) {
            const auto point=sceneItemCenter(name);
            nameSpot=QStringLiteral("%1,%2 / %3").arg(point.x()).arg(point.y()).arg(name->isVisible());
            mouse(QEvent::MouseMove,point,Qt::NoButton);
            check("图层名称行沿用普通选择箭头",testWindow->cursor().shape()==Qt::BitmapCursor &&
                  testWindow->cursor().hotSpot()==QPoint(3,2));
            drag(Qt::LeftButton,point,point);
            drag(Qt::LeftButton,point,point);
        }
        QEventLoop nameReady;
        QTimer::singleShot(25,&nameReady,&QEventLoop::quit);
        nameReady.exec();
        auto *input=ui(QStringLiteral("layerRenameInput-")+front);
        const bool renameFocused=input && input->isVisible() && input->hasActiveFocus();
        auto *inspectorPanel=ui("inspectorPanel");
        if (renameFocused && inspectorPanel) {
            input->setProperty("text",QStringLiteral("前景框"));
            const auto blank=inspectorPanel->mapToScene({inspectorPanel->width()/2,inspectorPanel->height()-52});
            drag(Qt::LeftButton,blank,blank);
        }
        const auto renamedLabel=rowProperty(front,"label").toString();
        results.append(QVariantMap{{"name","左键双击图层名称后点击侧栏空白提交改名"},
            {"ok",renameFocused && !input->hasActiveFocus() && !input->isVisible() && renamedLabel==QStringLiteral("前景框")},
            {"detail",QStringLiteral("name=%1, focus=%2, label=%3").arg(nameSpot).arg(renameFocused).arg(renamedLabel)}});
        if (auto *name=ui(nameObject(middle))) {
            const auto point=sceneItemCenter(name);
            mouse(QEvent::MouseButtonPress,point,Qt::LeftButton,Qt::ControlModifier);
            mouse(QEvent::MouseButtonRelease,point,Qt::LeftButton,Qt::ControlModifier);
        }
        const auto openLayerContext=[&](const QString &id) {
            if (auto *layerTree=ui("layerTree")) QMetaObject::invokeMethod(layerTree,"forceLayout");
            auto *name=ui(nameObject(id));
            if (!name || !name->isVisible()) return false;
            const auto point=sceneItemCenter(name);
            mouse(QEvent::MouseMove,point,Qt::NoButton);
            drag(Qt::RightButton,point,point);
            const auto *menu=root->findChild<QObject *>("layerContextMenu");
            return menu && menu->property("visible").toBool();
        };
        const bool openedContext=openLayerContext(front);
        check("图层右键菜单保留多选且顶部仅有批量切换工具",openedContext &&
              rowProperty(front,"selected").toBool() && rowProperty(middle,"selected").toBool() &&
              !ui("groupLayersButton"));
        const bool grouped=openedContext && clickItem("layerContextGroup");
        const auto group=rowProperty(front,"parent").toString();
        check("侧栏 Ctrl 多选后能编组并保留内部层序",grouped && !group.isEmpty() &&
              rowProperty(middle,"parent").toString()==group &&
              backend.layerList().first().toMap().value("id").toString()==group);
        if (!group.isEmpty()) {
            const bool renamed=backend.renameLayer(group,QStringLiteral("前景对象"));
            QEventLoop groupLayout;
            QTimer::singleShot(45,&groupLayout,&QEventLoop::quit);
            groupLayout.exec();
            const bool folded=clickItem(QStringLiteral("layerFold-")+group) &&
                              !rowProperty(group,"expanded").toBool();
            const bool expandClicked=clickItem("toggleLayerGroups");
            const bool expanded=rowProperty(group,"expanded").toBool();
            results.append(QVariantMap{{"name","组可以命名和收起，重新展开恢复子层"},
                {"ok",renamed && folded && expandClicked && expanded &&
                      rowProperty(group,"label").toString()==QStringLiteral("前景对象")},
                {"detail",QStringLiteral("fold=%1 expand=%2/%3").arg(folded).arg(expandClicked).arg(expanded)}});
            const auto dragLayer=[&](const QString &id,const QString &target,double fraction) {
                if (auto *layerTree=ui("layerTree")) QMetaObject::invokeMethod(layerTree,"forceLayout");
                auto *from=ui(nameObject(id));
                auto *to=ui(QStringLiteral("layerRow-")+target);
                if (!from || !to || !from->isVisible() || !to->isVisible()) return false;
                const auto startPoint=sceneItemCenter(from);
                const auto endPoint=to->mapToScene({to->width()/2,to->height()*fraction});
                mouse(QEvent::MouseMove,startPoint,Qt::NoButton);
                mouse(QEvent::MouseButtonPress,startPoint);
                mouse(QEvent::MouseMove,startPoint+QPointF(0,14));
                mouse(QEvent::MouseMove,endPoint);
                auto *panel=ui("layersPanel");
                const auto dragID=panel->property("dragId").toString();
                const auto destination=panel->property("dropId").toString();
                const auto mode=panel->property("placement").toString();
                mouse(QEvent::MouseButtonRelease,endPoint);
                results.append(QVariantMap{{"name",QStringLiteral("图层拖动预览命中")},
                    {"ok",dragID==id && destination==target && !mode.isEmpty()},
                    {"detail",QStringLiteral("active=%1 target=%2 mode=%3 parent=%4")
                              .arg(dragID,destination,mode,rowProperty(id,"parent").toString())}});
                return true;
            };
            check("拖动子层到顶层行边界能够脱组并改变叠放次序",
                  dragLayer(front,back,0.1) && rowProperty(front,"parent").toString().isEmpty() &&
                  backend.layerList().at(2).toMap().value("id").toString()==front);
            check("拖动图层到组行中心能够入组，拒绝组移入自身",
                  dragLayer(front,group,.5) && rowProperty(front,"parent").toString()==group &&
                  !backend.moveLayer(group,group,"into"));
            const auto center=backend.document().find(front)->geometryCenter();
            check("锁定组会保留画面并阻止拾取子层",
                  clickItem(QStringLiteral("layerLock-")+group) &&
                  backend.document().isVisible(*backend.document().find(front)) &&
                  !backend.document().hitTest(center));
            check("隐藏组的子层从画面及拾取中排除",
                  clickItem(QStringLiteral("layerEye-")+group) &&
                  !backend.document().isVisible(*backend.document().find(front)) &&
                  !backend.document().hitTest(center));
            const auto layersPath=scratch.filePath("layer-tree.trace");
            check("工程重开保留命名、层级、锁定和隐藏",
                  backend.saveTo(layersPath) && backend.openFrom(layersPath) &&
                  rowProperty(front,"label").toString()==QStringLiteral("前景框") &&
                  rowProperty(front,"parent").toString()==group && rowProperty(group,"locked").toBool() &&
                  rowProperty(group,"hidden").toBool());
            const auto visibleExport=scratch.filePath("layer-visible.png");
            const bool exportedVisible=backend.exportTo(visibleExport,"content",96,true);
            const QImage layerImage(visibleExport);
            check("导出与自动裁切均排除隐藏图层",exportedVisible && !layerImage.isNull() && layerImage.width()<100);
            check("批量隐藏与显示生效并可撤销",
                  clickItem("toggleLayerVisibility") && !backend.contentBounds().isEmpty() &&
                  clickItem("toggleLayerVisibility") && backend.contentBounds().isEmpty() &&
                  (backend.undo(),!backend.contentBounds().isEmpty()));
            check("批量锁定与解锁在项目重开后仍可用",
                  clickItem("toggleLayerLocks") && rowProperty(back,"locked").toBool() &&
                  clickItem("toggleLayerLocks") && !rowProperty(back,"locked").toBool());
            const auto beforeCollapse=viewport->viewOrigin();
            check("侧栏重新展开保留上次的图层标签和画布视图",
                  clickItem("toggleInspector") && clickItem("toggleInspector") &&
                  root->property("inspectorTab").toString()=="layers" && viewport->viewOrigin()==beforeCollapse);
            QEventLoop reopenReady;
            QTimer::singleShot(45,&reopenReady,&QEventLoop::quit);
            reopenReady.exec();
            check("取消编组保留组内图形",openLayerContext(group) && clickItem("layerContextUngroup") &&
                  !backend.document().hasLayer(group) && backend.itemCount()==3);
            backend.undo();
            const auto layerPromptVisible=[&] {
                const auto *prompt=root->findChild<QObject *>("layerDeletePrompt");
                return prompt && prompt->property("visible").toBool();
            };
            check("删除图层组先确认，取消后保留内容",
                  openLayerContext(group) && clickItem("layerContextDelete") && layerPromptVisible() &&
                  clickItem("dialogCancel") && backend.document().hasLayer(group) && backend.itemCount()==3);
            check("确认删除组会删除其中的图层而保留其他对象",
                  openLayerContext(group) && clickItem("layerContextDelete") && layerPromptVisible() &&
                  clickItem("dialogConfirm") && !backend.document().hasLayer(group) &&
                  backend.itemCount()==1 && backend.document().find(back));
            backend.undo();
            check("删除组可一步撤销并恢复层级",
                  backend.document().hasLayer(group) && backend.itemCount()==3 &&
                  rowProperty(front,"parent").toString()==group);
            check("可以删除空组",backend.moveLayer(front,{},"root") &&
                  backend.moveLayer(middle,{},"root") && backend.deleteLayers({group}) &&
                  !backend.document().hasLayer(group) && backend.itemCount()==3);
        }
    }
    // Exercise the real server while genuine window events own a transaction.
    auto rpc=[&](QVariantMap request) {
        QLocalSocket socket;
        QEventLoop loop;
        QObject::connect(&socket,&QLocalSocket::readyRead,&loop,[&]{ if (socket.canReadLine()) loop.quit(); });
        socket.connectToServer(qEnvironmentVariable("SCISKETCH_PIPE"));
        socket.write(QJsonDocument(QJsonObject::fromVariantMap(request)).toJson(QJsonDocument::Compact)+'\n');
        QTimer::singleShot(2000,&loop,&QEventLoop::quit);
        loop.exec();
        return QJsonDocument::fromJson(socket.readLine()).object().toVariantMap();
    };
    backend.newDocument();
    backend.command({{"op","add"},{"type","rect"},{"w",80},{"h",80}});
    backend.flushDraft();
    auto draftBytes=[&]{
        QFile f(backend.draftUrl().toLocalFile());
        return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};
    };
    const auto committed=draftBytes();
    auto started=backend.beginPropertyAdjustment() &&
                 backend.previewPropertyAdjustment("object",{{"width",12.0}});
    auto query=rpc({{"op","info"}});
    check("T01 查询不提交拖动预览",started && query["ok"].toBool() && query["previewActive"].toBool()
          && backend.previewing());
    auto denied=rpc({{"op","ui"},{"action","key"},{"key","Delete"}});
    check("T02 输入模拟不能绕过编辑保护",denied["code"]=="USER_BUSY" && backend.itemCount()==1);
    QEventLoop draftWait;
    QTimer::singleShot(670,&draftWait,&QEventLoop::quit);
    draftWait.exec();
    backend.flushDraft();
    backend.finishPropertyAdjustment(false);
    check("T09 草稿只含已确认图形",!committed.isEmpty() && draftBytes()==committed);
    {
        backend.newDocument();
        root->setProperty("currentTool","select");
        if (!viewport->fineTune()) clickItem("fineMode");
        trace::Item line;
        line.points={{0,0},{100,0}};
        backend.addDrawnItem(line);
        const auto id=backend.document().items.first().id;
        line.pos={100,0};
        backend.addDrawnItem(line);
        backend.selectPart(id,-1,1);
        QCoreApplication::processEvents();
        check("微调重合端点点击连接合成单层",backend.itemCount()==2 && clickItem("pathNodeAction") &&
              backend.itemCount()==1 && backend.document().items.first().edges.size()==2);
        backend.undo();
        check("一步撤销端点连接",backend.itemCount()==2);
        backend.selectCanvasItems({id});
        const auto saved=backend.command({{"op","library"},{"action","save"},{"name","预览测试"}});
        auto *placement=root->findChild<QQuickItem *>("localPlacement");
        if (placement && saved.value("ok").toBool()) {
            placement->setProperty("componentName","预览测试");
            const QPointF where(540,360);
            mouse(QEvent::MouseMove,where,Qt::NoButton);
            check("本机元件指针预览不写入工程",backend.itemCount()==2 && placement->isVisible() &&
                  root->property("editingActive").toBool());
            key(Qt::Key_Escape,Qt::NoModifier);
            check("取消本机元件预览",backend.itemCount()==2 && !placement->isVisible());
            placement->setProperty("componentName","预览测试");
            drag(Qt::LeftButton,where,where);
            check("本机元件单击放置后退出",backend.itemCount()==3 && !placement->isVisible());
            backend.command({{"op","library"},{"action","delete"},{"name","预览测试"},{"confirm",true}});
        } else check("本机元件预览入口",false);
        if (viewport->fineTune()) clickItem("coarseMode");
    }
    backend.newDocument();
    root->setProperty("currentTool","line");
    mouse(QEvent::MouseButtonPress,{510,380});
    mouse(QEvent::MouseMove,{600,400});
    auto *hintSurface=root->findChild<QQuickItem*>("contextHint");
    auto hintIs=[hintSurface](QString id) {
        return hintSurface && hintSurface->isVisible() && hintSurface->property("scenario").toString()==id;
    };
    check("HINT 拖动显示精确输入入口",hintIs("H103"));
    check("PTR03 直线显示长度和角度",viewport->measurements().size()==2);
    for(int code:{Qt::Key_1,Qt::Key_8,Qt::Key_0}) key(code,Qt::NoModifier);
    mouse(QEvent::MouseButtonRelease,{600,400});
    check("HINT 松手提示保留预览",hintIs("H111"));
    check("PTR03 松开保留预览",viewport->dragging() && backend.itemCount()==0);
    for(int code:{Qt::Key_Tab,Qt::Key_3,Qt::Key_0,Qt::Key_Return}) key(code,Qt::NoModifier);
    const auto precise=backend.document().items.value(0).points;
    check("PTR03 180 px 30°",precise.size()==2 && QLineF(precise.last()-precise.first(),QPointF(90*std::sqrt(3.),-90)).length()<1e-6);
    backend.newDocument();
    root->setProperty("currentTool","line");
    mouse(QEvent::MouseButtonPress,{510,380});
    mouse(QEvent::MouseMove,{610,410});
    const auto originalEnd=viewport->dragCursor();
    key(Qt::Key_7,Qt::NoModifier);
    mouse(QEvent::MouseButtonRelease,{610,410});
    key(Qt::Key_Escape,Qt::NoModifier);
    check("PTR03 Esc 恢复自由预览",viewport->dragging() && backend.itemCount()==0 &&
          viewport->dragCursor()==originalEnd);
    key(Qt::Key_Escape,Qt::NoModifier);
    check("PTR03 再次取消无残留",!viewport->dragging() && viewport->measurements().isEmpty() && !backend.itemCount());
    root->setProperty("currentTool","place");
    viewport->setPendingSymbol("标准圆形");
    mouse(QEvent::MouseButtonPress,{510,380});
    mouse(QEvent::MouseMove,{610,410});
    key(Qt::Key_4,Qt::NoModifier);
    key(Qt::Key_2,Qt::NoModifier);
    mouse(QEvent::MouseButtonRelease,{610,410});
    key(Qt::Key_Return,Qt::NoModifier);
    check("PTR03 圆形半径输入",backend.itemCount()==1 && backend.document().items.value(0).w==84);
    backend.newDocument();
    root->setProperty("currentTool","cubic");
    drag(Qt::LeftButton,{510,380},{510,380});
    check("T03 未完成锚点禁止外部修改",backend.pendingOnBoard(0) &&
        rpc({{"op","add"},{"type","rect"}})["code"]=="USER_BUSY");
    key(Qt::Key_Escape,Qt::NoModifier);
    rpc({{"op","tool"},{"name","cubic"},{"action","set"}});
    auto first=rpc({{"op","ui"},{"action","click"},{"x",500},{"y",380}});
    check("CLI 创建的路径归属可查询",first["interactionOwner"]=="cli" && !first["busy"].toBool());
    drag(Qt::LeftButton,{580,390},{580,390});
    auto takeover=rpc({{"op","tool"},{"action","cancel"}});
    check("HINT 接管通知",hintIs("result") && root->property("showHint").toString().contains("已接手"));
    check("T04 用户接管保留原有锚点",first["ok"].toBool() && takeover["code"]=="USER_BUSY" &&
          backend.activePath().anchors.size()==2);
    const auto pendingCubic=backend.activePath();
    check("T10 桌面新增画板暂停曲线",clickItem("addBoardButton") &&
          backend.activeBoard()==1 && backend.pendingOnBoard(0));
    const auto idle=rpc({{"op","info"}});
    const auto resumed=rpc({{"op","board.activate"},{"index",0}});
    const auto deniedCancel=rpc({{"op","tool"},{"action","cancel"}});
    check("切回用户接管的路径仍拒绝外部取消",idle["interactionOwner"]=="none" &&
          resumed["ok"].toBool() && deniedCancel["interactionOwner"]=="user" &&
          deniedCancel["code"]=="USER_BUSY" && backend.activePath().anchors.size()==2);
    backend.switchBoard(1);
    root->setProperty("currentTool","pen");
    drag(Qt::LeftButton,{500,370},{500,370});
    const auto pendingPen=backend.activePath();
    check("T10 菜单离开单锚点并恢复曲线",clickItem("boardSwitcher") && clickItem("boardChoice-0") &&
          backend.pendingOnBoard(1) && backend.itemCount()==0 &&
          backend.activePath().anchors==pendingCubic.anchors &&
          backend.activePath().handles==pendingCubic.handles);
    check("T10 菜单切回单锚点",clickItem("boardSwitcher") && clickItem("boardChoice-1") &&
          backend.itemCount()==0 && pendingPen.anchors.size()==1 &&
          backend.activePath().anchors==pendingPen.anchors && backend.activePath().tool==pendingPen.tool);
    QCloseEvent closing;
    QCoreApplication::sendEvent(testWindow,&closing);
    auto *prompt=root->findChild<QObject*>("pendingPathsDialog");
    check("T11 关闭前提示全部未完成路径",!closing.isAccepted() && prompt &&
          prompt->property("visible").toBool() && backend.pendingPaths().size()==2);
    if (prompt) QMetaObject::invokeMethod(prompt,"reject");
    check("无效路径阻止部分提交",!backend.resolvePaths(true) && backend.pendingPaths().size()==2);
    backend.resolvePaths(false);
    backend.newDocument();
    backend.command({{"op","add"},{"type","rect"}});
    const auto originalState=backend.document().state();
    auto beforeImage=scratch.filePath("before-theme.png");
    auto afterImage=scratch.filePath("after-theme.png");
    bool exportedBefore=backend.exportTo(beforeImage,"all",96,true);
    QMetaObject::invokeMethod(root,"testPalette",Q_ARG(QVariant,QVariant(true)));
    const bool paletteChanged=viewport && viewport->overlayColors().value("selectionOutline").value<QColor>()==QColor("#00aa11");
    check("T15 辅助色变化不改变作品导出",paletteChanged && exportedBefore &&
        backend.exportTo(afterImage,"all",96,true) && QImage(beforeImage)==QImage(afterImage) &&
        backend.document().state()==originalState);
    QMetaObject::invokeMethod(root,"testPalette",Q_ARG(QVariant,QVariant(false)));
    int failures = 0;
    for (const QVariant &entry : results) {
        const QVariantMap row = entry.toMap();
        const bool ok = row.value(QStringLiteral("ok")).toBool();
        if (!ok)
            ++failures;
        qInfo("%s %s %s", ok ? "PASS" : "FAIL",
              qPrintable(row.value(QStringLiteral("name")).toString()),
              qPrintable(row.value(QStringLiteral("detail")).toString()));
    }
    QJsonArray array;
    for (const QVariant &entry : results)
        array.append(QJsonObject::fromVariantMap(entry.toMap()));
    QFile out(selfTestPath);
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        out.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
    return failures == 0 ? 0 : 1;
}
