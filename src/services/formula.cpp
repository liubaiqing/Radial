#include "services/formula.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSvgRenderer>
#include <QTimer>

namespace trace {

namespace {
QString keyOf(const QString &source, const QColor &color, double pixelHeight)
{
    return QStringLiteral("%1|%2|%3").arg(color.name(), QString::number(pixelHeight, 'f', 1), source);
}
} // namespace

FormulaService &FormulaService::instance()
{
    static FormulaService service;
    return service;
}

FormulaService::~FormulaService()
{
    if (m_process.state() == QProcess::NotRunning) return;
    m_process.disconnect(this);
    m_process.closeWriteChannel();
    if (!m_process.waitForFinished(500)) {
        m_process.kill();
        m_process.waitForFinished(500);
    }
}

FormulaService::FormulaService(QObject *parent)
    : QObject(parent)
{
    const QString root = QCoreApplication::applicationDirPath();
    const QString script = QFileInfo::exists(root + QStringLiteral("/formula.cjs"))
                               ? root + QStringLiteral("/formula.cjs")
                               : QStringLiteral(TRACE_SOURCE_DIR) + QStringLiteral("/formula.cjs");
    QString node = root + QStringLiteral("/node.exe");
    if (!QFileInfo::exists(node))
        node = QStringLiteral("node");
    if (!QFileInfo::exists(script)) {
        qWarning("公式服务缺失：%s", qPrintable(script));
        return;
    }
    m_process.start(node, {script});
    if (!m_process.waitForStarted(3000)) {
        qWarning("公式服务启动失败：%s", qPrintable(m_process.errorString()));
        return;
    }
    m_available = true;
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &FormulaService::drain);
}

void FormulaService::drain()
{
    while (m_process.canReadLine()) {
        const QJsonObject reply = QJsonDocument::fromJson(m_process.readLine()).object();
        const QString source = reply.value(QStringLiteral("text")).toString();
        m_pending.remove(source);
        if (!reply.contains(QStringLiteral("svg")))
            continue;
        auto *renderer = new QSvgRenderer(reply.value(QStringLiteral("svg")).toString().toUtf8());
        if (!renderer->isValid()) {
            delete renderer;
            continue;
        }
        for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
            Q_UNUSED(it)
        }
        const QString base = source;
        // 颜色与字号在渲染阶段无关，缓存按「源码」索引，绘制时按需缩放
        m_cache.insert(base, renderer);
    }
    emit rendered();
}

void FormulaService::request(const QString &source, const QColor &color, double pixelHeight)
{
    const QString key = keyOf(source, color, pixelHeight);
    if (m_cache.contains(key) || m_pending.contains(source) || !m_available)
        return;
    if (m_cache.contains(source)) {
        m_cache.insert(key, m_cache.value(source));
        return;
    }
    m_pending.insert(source);
    const QJsonObject request{{QStringLiteral("id"), source},
                              {QStringLiteral("text"), source},
                              {QStringLiteral("color"), color.name()}};
    m_process.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
}

QSvgRenderer *FormulaService::renderer(const QString &source, const QColor &color, double pixelHeight)
{
    const QString key = keyOf(source, color, pixelHeight);
    if (m_cache.contains(key))
        return m_cache.value(key);
    if (m_cache.contains(source))
        return m_cache.value(source);
    request(source, color, pixelHeight);
    return nullptr;
}

} // namespace trace
