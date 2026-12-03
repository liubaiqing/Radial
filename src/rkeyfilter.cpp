#include "rkeyfilter.h"

#include <QKeyEvent>

namespace trace {

RKeyFilter::RKeyFilter(QObject *parent)
    : QObject(parent)
{
}

bool RKeyFilter::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched)
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return false;
    auto *key = static_cast<QKeyEvent *>(event);
    if (key->key() != Qt::Key_R || key->isAutoRepeat())
        return false;
    // Shift+R 不参与手势；Ctrl/Alt 组合键留给系统
    if (key->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return false;

    if (event->type() == QEvent::KeyPress)
        emit pressed();
    else
        emit released();
    return true;
}

} // namespace trace
