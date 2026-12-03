#pragma once

#include <QObject>

namespace trace {

// 应用级 R 键桥：无边框窗口下 QML 焦点不可靠，直接在事件过滤器里接键并转发给 QML
class RKeyFilter : public QObject
{
    Q_OBJECT
public:
    explicit RKeyFilter(QObject *parent = nullptr);

signals:
    void pressed();
    void released();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};

} // namespace trace
