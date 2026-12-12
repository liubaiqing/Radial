#include <QGuiApplication>
#include <QVariant>
#include "rkeyfilter.h"

#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

namespace trace {

RKeyFilter::RKeyFilter(QObject *parent)
    : QObject(parent)
{
}

int RKeyFilter::shortcutCombination(int key, int modifiers) const
{
    const auto supported = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    auto normalized = Qt::KeyboardModifiers(modifiers) & supported;
    if (key == Qt::Key_Plus && (normalized == Qt::ControlModifier ||
                                normalized == (Qt::ControlModifier | Qt::ShiftModifier))) {
        return QKeyCombination(Qt::ControlModifier, Qt::Key_Equal).toCombined();
    }
    return QKeyCombination(normalized, Qt::Key(key)).toCombined();
}

bool RKeyFilter::canAssignShortcut(int combination) const
{
    const auto binding = QKeyCombination::fromCombined(combination);
    const auto key = binding.key();
    const auto modifiers = binding.keyboardModifiers();
    const bool letter = key >= Qt::Key_A && key <= Qt::Key_Z;
    const bool function = key >= Qt::Key_F1 && key <= Qt::Key_F24;
    if (modifiers == Qt::NoModifier)
        return (letter && key != Qt::Key_R) || function || key == Qt::Key_Delete;
    if (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Space)
        return false;
    if (modifiers == Qt::ShiftModifier || modifiers == Qt::AltModifier)
        return function;
    return (key >= Qt::Key_Exclam && key <= Qt::Key_AsciiTilde) || function || key == Qt::Key_Delete;
}

QString RKeyFilter::shortcutText(int combination) const
{
    return QKeySequence(QKeyCombination::fromCombined(combination)).toString(QKeySequence::NativeText);
}

bool RKeyFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease && qobject_cast<QQuickWindow *>(watched))
        emit pointerReleased();
    if (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonDblClick) {
        if (auto *window=qobject_cast<QQuickWindow *>(watched)) {
            const auto *mouse=static_cast<QMouseEvent *>(event);
            emit pointerPressed(mouse->position());
            QPointer<QQuickItem> editor=window->activeFocusItem();
            if (editor && editor->property("cursorPosition").isValid() &&
                !editor->contains(editor->mapFromScene(mouse->position()))) {
                emit outsideTextEditorPressed();
                if (editor && editor->hasActiveFocus()) editor->setFocus(false,Qt::MouseFocusReason);
            }
        }
        return false;
    }
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return false;
    auto *key = static_cast<QKeyEvent *>(event);
    if (!key->isAutoRepeat()) {
        const bool held=event->type()==QEvent::KeyPress;
        if (key->key()==Qt::Key_Shift) emit modifierChanged(Qt::ShiftModifier,held);
        if (key->key()==Qt::Key_Control) emit modifierChanged(Qt::ControlModifier,held);
        if (key->key()==Qt::Key_Alt) emit modifierChanged(Qt::AltModifier,held);
    }
    if (key->key() != Qt::Key_R)
        return false;
    // Shift+R 不参与手势；Ctrl/Alt 组合键留给系统
    if (auto focus = QGuiApplication::focusObject(); focus && (focus->property("cursorPosition").isValid() ||
                                                              focus->property("shortcutCaptureActive").toBool()))
        return false;
    if (event->type() == QEvent::KeyPress && key->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return false;

    if (key->isAutoRepeat())
        return true;
    if (event->type() == QEvent::KeyPress)
        emit pressed();
    else
        emit released();
    return true;
}

} // namespace trace
