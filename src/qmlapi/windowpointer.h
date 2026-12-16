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
        refresh();
    }

private slots:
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
        m_style=style;
        m_cursor=style.render();
        m_window->contentItem()->setCursor(*m_cursor);
        if (active) m_window->setCursor(*m_cursor);
    }

protected:
    bool eventFilter(QObject *,QEvent *event) override {
        if (event->type()==QEvent::DevicePixelRatioChange) refresh();
        if (event->type()==QEvent::CursorChange && m_cursor && m_window->cursor().shape()==Qt::ArrowCursor)
            m_window->setCursor(*m_cursor);
        return false;
    }
private:
    QQuickWindow *m_window;
    ToolCursor m_style;
    std::optional<QCursor> m_cursor;
};
}
