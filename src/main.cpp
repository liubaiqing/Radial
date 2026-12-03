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
#include <QDebug>
#include <QMetaObject>
#include <QVariant>

#include "qmlapi/backend.h"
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

    QString shotPath;
    QString demoRing;
    QString demoSubject;
    int demoHot = -1;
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
    }

    loadFonts();
    trace::Backend backend;
    if (demo)
        backend.seedDemo();

    qmlRegisterType<trace::BoardItem>("Trace", 1, 0, "Board");

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("editor"), &backend);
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
