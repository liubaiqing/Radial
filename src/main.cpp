#include "branding.h"
#include <QTemporaryDir>
#include <QUuid>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include "qmlapi/windowpointer.h"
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
#include <QKeyEvent>
#include <QMetaObject>
#include <QVariant>

#include "cli/server.h"
#include "interaction/controller.h"
#include "qmlapi/backend.h"
#include "rkeyfilter.h"
#include "qmlapi/boarditem.h"

int runDesktopTests(QGuiApplication &app,QObject *root,trace::Backend &backend,const QTemporaryDir &scratch,const QString &selfTestPath);

namespace {

QString g_root;
QString g_source;

QString asset(const QString &relative)
{
    const QString deployed = g_root + relative;
    if (QFileInfo::exists(deployed))
        return deployed;
    return g_source + relative;
}

void loadFonts()
{
    const QStringList faces{
        QStringLiteral("/assets/fonts/NotoSansSC-Regular.ttf"),
        QStringLiteral("/assets/fonts/NotoSansSC-Bold.ttf"),
        QStringLiteral("/assets/fonts/IBMPlexMono-Regular.ttf"),
        QStringLiteral("/assets/fonts/IBMPlexMono-Medium.ttf"),
        QStringLiteral("/assets/fonts/IBMPlexMono-SemiBold.ttf"),
        QStringLiteral("/assets/fonts/InstrumentSerif-Regular.ttf"),
        QStringLiteral("/assets/fonts/InstrumentSerif-Italic.ttf"),
        QStringLiteral("/assets/fonts/DMSans-Italic.ttf")
    };
    for (const QString &face : faces) {
        const QString path = asset(face);
        if (!QFileInfo::exists(path))
            continue;
        if (QFontDatabase::addApplicationFont(path) < 0)
            qWarning("字体装载失败：%s", qPrintable(path));
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Trace"));
    QGuiApplication::setOrganizationName(QStringLiteral("Trace"));
    QGuiApplication::setApplicationDisplayName(trace::brand::title);
    QGuiApplication::setApplicationVersion(QStringLiteral(TRACE_VERSION));
    QGuiApplication::setWindowIcon(QIcon(":/assets/branding/radial.ico"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    g_root = QCoreApplication::applicationDirPath();
    g_source = QStringLiteral(TRACE_SOURCE_DIR);

    // WIN32 子系统下没有控制台：设置 TRACE_LOG=1 可把 qWarning/qInfo 落到 trace.log
    if (qEnvironmentVariableIsSet("TRACE_LOG")) {
        const QString logPath = g_root + QStringLiteral("/trace.log");
        qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &, const QString &message) {
            static QFile log;
            if (!log.isOpen()) {
                log.setFileName(QCoreApplication::applicationDirPath() + QStringLiteral("/trace.log"));
                log.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
            }
            if (log.isOpen()) {
                log.write(QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8() + " ["
                          + QByteArray::number(int(type)) + "] " + message.toUtf8() + "\n");
                log.flush();
            }
        });
    }

    QString shotPath;
    QString demoRing;
    QString demoSubject;
    int demoHot = -1;
    int demoSelect = -1;
    QString demoPanel;
    QString demoCut;
    QString selfTestPath;
    bool demo = false;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--shot") && i + 1 < argc)
            shotPath = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg == QLatin1String("--demo"))
            demo = true;
        else if (arg == QLatin1String("--ring") && i + 1 < argc)
            demoRing = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg == QLatin1String("--ring-subject") && i + 1 < argc)
            demoSubject = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg == QLatin1String("--ring-hot") && i + 1 < argc)
            demoHot = QString::fromLocal8Bit(argv[i + 1]).toInt();
        else if (arg == QLatin1String("--select") && i + 1 < argc)
            demoSelect = QString::fromLocal8Bit(argv[i + 1]).toInt();
        else if (arg == QLatin1String("--panel") && i + 1 < argc)
            demoPanel = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg == QLatin1String("--cut") && i + 1 < argc)
            demoCut = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg == QLatin1String("--selftest") && i + 1 < argc)
            selfTestPath = QString::fromLocal8Bit(argv[i + 1]);
    }

    QTemporaryDir scratch;
    if (demo || !demoRing.isEmpty() || !selfTestPath.isEmpty()) {
        if (!scratch.isValid()) return 1;
        qputenv("SCISKETCH_DATA_DIR", scratch.path().toUtf8());
        if (!selfTestPath.isEmpty()) {
            QGuiApplication::setApplicationName("TraceSelfTest");
            qputenv("SCISKETCH_PIPE", QByteArray("Trace.Test.") + QByteArray::number(QCoreApplication::applicationPid()));
        }
    }
    loadFonts();
    trace::Backend backend;
    if (demo)
        backend.seedDemo();
    else if (!demoRing.isEmpty())
        backend.seedDemo();
    else if (QFileInfo::exists(backend.draftUrl().toLocalFile()) && !backend.restoreDraft()) {
        const QString path = backend.draftUrl().toLocalFile();
        if (!QFile::copy(path, path + ".unreadable-" + QUuid::createUuid().toString(QUuid::WithoutBraces))) {
            qCritical("Cannot preserve unreadable draft");
            return 1;
        }
        backend.setHint(QStringLiteral("草稿无法读取，原件已保留在草稿目录"));
    }

    const QString pipeName = qEnvironmentVariable("SCISKETCH_PIPE", QStringLiteral("Trace.Editor"));
    trace::InteractionController interaction(&backend);
    trace::CliServer cliServer(&backend,interaction);
    if (cliServer.listen(pipeName))
        qInfo("命令行管道就绪：%s", qPrintable(pipeName));
    else
        qWarning("命令行管道启动失败：%s", qPrintable(cliServer.errorString()));

    qmlRegisterType<trace::BoardItem>("Trace", 1, 0, "Board");

    trace::RKeyFilter rkey;
    app.installEventFilter(&rkey);

    QQmlApplicationEngine engine;
    // Only isolated automation opts into a separate preferences file.
    const auto preferencesFile=qEnvironmentVariable("TRACE_SETTINGS_FILE");
    engine.rootContext()->setContextProperty("isolatedSettingsUrl",
        preferencesFile.isEmpty()?QUrl{}:QUrl::fromLocalFile(preferencesFile));
    engine.rootContext()->setContextProperty("brand",trace::brand::resources());
    engine.rootContext()->setContextProperty(QStringLiteral("editor"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("rkey"), &rkey);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Trace", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *workspaceWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    new trace::WindowPointer(workspaceWindow);
    QObject::connect(&interaction,&trace::InteractionController::userTookOver,workspaceWindow,[workspaceWindow] {
        workspaceWindow->setProperty("showHint",QStringLiteral("已接手编辑 · AI 修改暂停至本次操作结束"));
    });
    interaction.attach(workspaceWindow,workspaceWindow->property("commandWorkspace").value<QObject*>());
    if (qEnvironmentVariableIsSet("TRACE_FRAME_TIMES")) {
        auto timer = std::make_shared<QElapsedTimer>();
        QObject::connect(workspaceWindow,&QQuickWindow::beforeSynchronizing,workspaceWindow,
                         [timer]{ timer->start(); },Qt::DirectConnection);
        QObject::connect(workspaceWindow,&QQuickWindow::frameSwapped,workspaceWindow,[timer]{
            if (timer->isValid()) qInfo("frame_us %lld",timer->nsecsElapsed()/1000);
        },Qt::DirectConnection);
    }
    if (!demoRing.isEmpty()) {
        QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "openDemoRing",
                                  Q_ARG(QVariant, demoRing), Q_ARG(QVariant, QVariant()),
                                  Q_ARG(QVariant, QVariant()));
        if (!demoSubject.isEmpty())
            QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "demoSetaSubject",
                                      Q_ARG(QVariant, demoSubject));
        if (demoHot >= 0)
            QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "demoHot",
                                      Q_ARG(QVariant, demoHot));
    }

    if (demoSelect >= 0)
        QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "demoSelect",
                                  Q_ARG(QVariant, demoSelect));
    if (!demoCut.isEmpty()) {
        const QStringList parts = demoCut.split(QLatin1Char(','));
        if (parts.size() == 4) {
            QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "demoCut",
                                      Q_ARG(QVariant, parts.at(0).toDouble()),
                                      Q_ARG(QVariant, parts.at(1).toDouble()),
                                      Q_ARG(QVariant, parts.at(2).toDouble()),
                                      Q_ARG(QVariant, parts.at(3).toDouble()));
        }
    }
    if (demoPanel == "object-menu" || demoPanel == "file" || demoPanel == "board-menu" || demoPanel == "curve-menu") {
        QObject *root = engine.rootObjects().constFirst();
        QTimer::singleShot(250, root, [root, demoPanel] {
            QMetaObject::invokeMethod(root, "demoPanel", Q_ARG(QVariant, demoPanel));
        });
    } else if (!demoPanel.isEmpty()) {
        QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "demoPanel",
                                  Q_ARG(QVariant, demoPanel));
    }

    if (!selfTestPath.isEmpty())
        return runDesktopTests(app,workspaceWindow,backend,scratch,selfTestPath);

    if (!shotPath.isEmpty()) {
        QTimer::singleShot(900, &app, [&engine, shotPath] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
                const QImage frame = window->grabWindow();
                if (frame.isNull() || !frame.save(shotPath))
                    qWarning("截图保存失败：%s", qPrintable(shotPath));
            }
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
