#include "capture/CaptureOverlay.h"

#include <QCursor>
#include <QFont>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QScreen>
#include <algorithm>
#include <cmath>

namespace tochinese {

CaptureOverlay::CaptureOverlay(QScreen* screen, const QPixmap& screenshot, QWidget* parent)
    : QWidget(parent,
              Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::X11BypassWindowManagerHint),
      m_screenshot(screenshot) {
    setAttribute(Qt::WA_DeleteOnClose, false);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setCursor(Qt::CrossCursor);
    setMouseTracking(true);

    if (screen) {
        setGeometry(screen->geometry());
    }
}

QRect CaptureOverlay::normalizedSelection() const {
    return QRect(m_startPos, m_currentPos).normalized().intersected(rect());
}

void CaptureOverlay::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    // Draw full monitor screenshot aligned to widget logical geometry.
    painter.drawPixmap(rect(), m_screenshot);

    // Dim the screen slightly to highlight the selection box.
    const QColor maskColor(0, 0, 0, 110);
    const QRect sel = m_dragging ? normalizedSelection() : QRect();

    if (sel.isValid() && sel.width() > 2 && sel.height() > 2) {
        // Paint dim mask around the 4 outer strips so the selected area stays 100% crisp.
        painter.fillRect(QRect(0, 0, width(), sel.top()), maskColor);
        painter.fillRect(QRect(0, sel.bottom() + 1, width(), height() - sel.bottom() - 1), maskColor);
        painter.fillRect(QRect(0, sel.top(), sel.left(), sel.height()), maskColor);
        painter.fillRect(QRect(sel.right() + 1, sel.top(), width() - sel.right() - 1, sel.height()), maskColor);

        // Selection border
        QPen borderPen(QColor(59, 130, 246), 2);
        painter.setPen(borderPen);
        painter.drawRect(sel.adjusted(0, 0, -1, -1));

        // Dimension badge
        const QString badge = QStringLiteral("%1 × %2  |  松开识别  ESC/右键取消")
                                  .arg(sel.width())
                                  .arg(sel.height());
        QFont font = painter.font();
        font.setPointSize(9);
        painter.setFont(font);
        const QFontMetrics fm(font);
        const QRect textBounds = fm.boundingRect(badge).adjusted(-8, -4, 8, 4);
        int badgeX = sel.left();
        int badgeY = sel.top() - textBounds.height() - 6;
        if (badgeY < 4) {
            badgeY = sel.top() + 6;
        }
        if (badgeX + textBounds.width() > width() - 4) {
            badgeX = std::max(4, width() - textBounds.width() - 4);
        }
        const QRect badgeRect(badgeX, badgeY, textBounds.width(), textBounds.height());
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(15, 23, 42, 215));
        painter.drawRoundedRect(badgeRect, 4, 4);
        painter.setPen(Qt::white);
        painter.drawText(badgeRect, Qt::AlignCenter, badge);
    } else {
        painter.fillRect(rect(), maskColor);

        // Subtle instruction hint at top-center of this screen
        const QString hint = QStringLiteral("拖拽框选需要翻译的英文区域（ESC 或右键取消）");
        QFont font = painter.font();
        font.setPointSize(10);
        painter.setFont(font);
        const QFontMetrics fm(font);
        const QRect textBounds = fm.boundingRect(hint).adjusted(-14, -7, 14, 7);
        const QRect pillRect((width() - textBounds.width()) / 2, 24,
                             textBounds.width(), textBounds.height());
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(15, 23, 42, 200));
        painter.drawRoundedRect(pillRect, 6, 6);
        painter.setPen(Qt::white);
        painter.drawText(pillRect, Qt::AlignCenter, hint);
    }
}

void CaptureOverlay::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton) {
        emit selectionCancelled();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_startPos = event->position().toPoint();
        m_currentPos = m_startPos;
        update();
    }
}

void CaptureOverlay::mouseMoveEvent(QMouseEvent* event) {
    if (m_dragging) {
        m_currentPos = event->position().toPoint();
        update();
    }
}

void CaptureOverlay::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || !m_dragging) {
        return;
    }
    m_dragging = false;
    m_currentPos = event->position().toPoint();
    const QRect logicalSel = normalizedSelection();

    if (logicalSel.width() < 6 || logicalSel.height() < 6) {
        emit selectionCancelled();
        return;
    }

    // Map widget logical coordinates to exact underlying QImage physical pixels.
    // This handles fractional / mixed per-monitor scaling accurately with zero drift.
    const QImage fullImage = m_screenshot.toImage();
    const double scaleX = static_cast<double>(fullImage.width()) / std::max(1, width());
    const double scaleY = static_cast<double>(fullImage.height()) / std::max(1, height());

    QRect physRect(
        static_cast<int>(std::round(logicalSel.x() * scaleX)),
        static_cast<int>(std::round(logicalSel.y() * scaleY)),
        static_cast<int>(std::round(logicalSel.width() * scaleX)),
        static_cast<int>(std::round(logicalSel.height() * scaleY))
    );
    physRect = physRect.intersected(fullImage.rect());

    if (physRect.width() < 4 || physRect.height() < 4) {
        emit selectionCancelled();
        return;
    }

    const QImage cropped = fullImage.copy(physRect);
    const QPoint globalPos = event->globalPosition().toPoint();
    emit regionCaptured(cropped, globalPos);
}

void CaptureOverlay::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        emit selectionCancelled();
        return;
    }
    QWidget::keyPressEvent(event);
}

} // namespace tochinese
