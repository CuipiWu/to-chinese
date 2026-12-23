#pragma once

#include <QImage>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QWidget>

class QScreen;

namespace tochinese {

// Full-screen translucent selection overlay bound to a single QScreen.
// Creating one overlay per QScreen avoids virtual-desktop scaling bugs on
// X11 multi-monitor setups with mixed / fractional DPI scaling.
class CaptureOverlay : public QWidget {
    Q_OBJECT

public:
    explicit CaptureOverlay(QScreen* screen, const QPixmap& screenshot, QWidget* parent = nullptr);
    ~CaptureOverlay() override = default;

signals:
    void regionCaptured(const QImage& croppedImage, const QPoint& globalAnchorPos);
    void selectionCancelled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QRect normalizedSelection() const;

    QPixmap m_screenshot;
    bool m_dragging = false;
    QPoint m_startPos;
    QPoint m_currentPos;
};

} // namespace tochinese
