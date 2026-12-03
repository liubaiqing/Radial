#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QFontDatabase>
#include <QFileInfo>
#include <QImage>
#include <QTimer>
#include <QDir>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QFile>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMetaObject>
#include <QVariant>

#include "cli/server.h"
#include "qmlapi/backend.h"
#include "rkeyfilter.h"
#include "qmlapi/boarditem.h"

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

    loadFonts();
    trace::Backend backend;
    if (demo)
        backend.seedDemo();
    else if (!demoRing.isEmpty())
        backend.seedDemo();
    else
        backend.restoreDraft();

    const QString pipeName = qEnvironmentVariable("SCISKETCH_PIPE", QStringLiteral("Trace.Editor"));
    trace::CliServer cliServer(&backend);
    if (cliServer.listen(pipeName))
        qInfo("命令行管道就绪：%s", qPrintable(pipeName));
    else
        qWarning("命令行管道启动失败：%s", qPrintable(cliServer.errorString()));

    qmlRegisterType<trace::BoardItem>("Trace", 1, 0, "Board");

    trace::RKeyFilter rkey;
    app.installEventFilter(&rkey);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("editor"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("rkey"), &rkey);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Trace", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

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
    if (!demoPanel.isEmpty())
        QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "demoPanel",
                                  Q_ARG(QVariant, demoPanel));

    if (!selfTestPath.isEmpty()) {
        QObject *root = engine.rootObjects().constFirst();
        QMetaObject::invokeMethod(root, "startSelfTest");
        QVariantList results = root->property("selfTestResults").toList();

        // 真实按键通路：经应用级事件过滤器注入 R 长按
        auto *press = new QKeyEvent(QEvent::KeyPress, Qt::Key_R, Qt::NoModifier, QStringLiteral("r"));
        QCoreApplication::postEvent(&app, press);
        QEventLoop loop;
        QTimer::singleShot(420, &loop, &QEventLoop::quit);
        loop.exec();
        const bool opened = root->property("ringOpenedProbe").toBool();
        QCoreApplication::sendEvent(&app, new QKeyEvent(QEvent::KeyRelease, Qt::Key_R, Qt::NoModifier, QStringLiteral("r")));
        results.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("R 键长按经事件过滤器开环")},
                                   {QStringLiteral("ok"), opened},
                                   {QStringLiteral("detail"), QStringLiteral("POST 模拟按键")}});
        QMetaObject::invokeMethod(root, "cancelRingProbe");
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
