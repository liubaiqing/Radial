#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QFontDatabase>
#include <QFileInfo>
#include <QImage>
#include <QTimer>
#include <QDir>
#include <QDebug>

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
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QLatin1String("--shot"))
            shotPath = QString::fromLocal8Bit(argv[i + 1]);
    }

    loadFonts();
    const QStringList families = QFontDatabase::families();
    QString uiFamily = QStringLiteral("Noto Sans SC");
    if (!families.contains(uiFamily)) {
        for (const QString &candidate : {QStringLiteral("Microsoft YaHei UI"),
                                         QStringLiteral("Microsoft YaHei"),
                                         QStringLiteral("SimHei")}) {
            if (families.contains(candidate)) {
                uiFamily = candidate;
                break;
            }
        }
        qInfo("回退界面字体：%s", qPrintable(uiFamily));
    }
    QFont base(uiFamily);
    base.setPixelSize(14);
    app.setFont(base);

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Trace", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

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
