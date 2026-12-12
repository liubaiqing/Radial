#pragma once

#include <QObject>
#include <QPointF>

namespace trace {

// 应用级 R 键桥：无边框窗口下 QML 焦点不可靠，直接在事件过滤器里接键并转发给 QML
class RKeyFilter : public QObject
{
    Q_OBJECT
public:
    explicit RKeyFilter(QObject *parent = nullptr);

    Q_INVOKABLE int shortcutCombination(int key, int modifiers) const;
    Q_INVOKABLE bool canAssignShortcut(int combination) const;
    Q_INVOKABLE QString shortcutText(int combination) const;

signals:
    void pressed();
    void released();
    void modifierChanged(int modifier, bool held);
    void outsideTextEditorPressed();
    void pointerPressed(QPointF position);
    void pointerReleased();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};

} // namespace trace
