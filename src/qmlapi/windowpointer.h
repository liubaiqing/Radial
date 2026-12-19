#pragma once
#include "rendering/toolcursor.h"
#include <QQuickWindow>
#include <QQuickItem>
#include <optional>

namespace trace {
// Keep the fallback local to this editor window. Native dialogs and other
// windows keep their system cursors.
class WindowPointer final : public QObject {
    Q_OBJECT
public:
    explicit WindowPointer(QQuickWindow *window) : QObject(window), m_window(window) {
        window->installEventFilter(this);
        connect(window,SIGNAL(pointerOptionsChanged()),this,SLOT(refresh()));
        connect(window,SIGNAL(panPressedChanged()),this,SLOT(syncPan()));
        refresh();
    }

private slots:
    void syncPan() {
        if (m_window->property("panPressed").toBool()) {
            if (!m_restore) m_restore=m_window->cursor();
            m_window->setCursor(m_closed);
        } else if (m_restore) {
            const auto previous=*m_restore;
            m_restore.reset();
            m_window->setCursor(previous);
        }
    }

    void refresh() {
        const auto options=m_window->property("pointerOptions").toMap();
        ToolCursor style;
        style.accent=options.value("accent").value<QColor>();
        style.size=options.value("size",28).toInt();
        style.contrast=options.value("contrast").toBool();
        style.dpr=m_window->effectiveDevicePixelRatio();
        if (m_cursor && m_style==style) return;
        const bool active=m_window->cursor().shape()==Qt::ArrowCursor ||
            (m_cursor && m_window->cursor().pixmap().cacheKey()==m_cursor->pixmap().cacheKey());
        const bool open=m_cursor && m_window->cursor().pixmap().cacheKey()==m_open.pixmap().cacheKey();
        m_style=style;
        m_cursor=style.render();
        m_window->contentItem()->setCursor(*m_cursor);
        style.shape=ToolCursor::Grab;
        m_open=style.render();
        style.shape=ToolCursor::Grabbing;
        m_closed=style.render();
        if (m_restore) syncPan();
        else if (open) m_window->setCursor(m_open);
        else if (active) m_window->setCursor(*m_cursor);
    }

protected:
    bool eventFilter(QObject *,QEvent *event) override {
        if (event->type()==QEvent::DevicePixelRatioChange) refresh();
        if (event->type()==QEvent::CursorChange && m_cursor) {
            const auto current=m_window->cursor();
            if (m_restore && current.pixmap().cacheKey()!=m_closed.pixmap().cacheKey()) {
                // The pointer may cross other controls during a captured pan.
                m_restore=current;
                m_window->setCursor(m_closed);
            } else if (current.shape()==Qt::ArrowCursor) m_window->setCursor(*m_cursor);
            else if (current.shape()==Qt::OpenHandCursor) m_window->setCursor(m_open);
        }
        return false;
    }
private:
    QQuickWindow *m_window;
    ToolCursor m_style;
    QCursor m_open,m_closed;
    std::optional<QCursor> m_restore;
    std::optional<QCursor> m_cursor;
};
}
