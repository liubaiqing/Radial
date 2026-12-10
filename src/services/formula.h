#pragma once

#include <QColor>
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QSet>

class QSvgRenderer;

namespace trace {

// LaTeX → SVG：本地 MathJax 子进程，按源码与颜色缓存
class FormulaService : public QObject
{
    Q_OBJECT
public:
    static FormulaService &instance();

    QSvgRenderer *renderer(const QString &source, const QColor &color, double pixelHeight);
    bool busy() const { return !m_pending.isEmpty(); }
    void request(const QString &source, const QColor &color, double pixelHeight);

signals:
    void rendered();

private:
    explicit FormulaService(QObject *parent = nullptr);
    ~FormulaService() override;
    void drain();

    QProcess m_process;
    QHash<QString, QSvgRenderer *> m_cache;
    QSet<QString> m_pending;
    bool m_available = false;
};

} // namespace trace
