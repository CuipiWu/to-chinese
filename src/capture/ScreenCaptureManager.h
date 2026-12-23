#pragma once

#include <QImage>
#include <QObject>
#include <QPoint>
#include <QVector>

namespace tochinese {

class CaptureOverlay;

class ScreenCaptureManager : public QObject {
    Q_OBJECT

public:
    explicit ScreenCaptureManager(QObject* parent = nullptr);
    ~ScreenCaptureManager() override;

    bool isCapturing() const { return !m_overlays.isEmpty(); }

    void startCapture();
    void cancelCapture();

signals:
    void captured(const QImage& image, const QPoint& globalAnchorPos);
    void cancelled();

private:
    void cleanupOverlays();

    QVector<CaptureOverlay*> m_overlays;
    CaptureOverlay* m_keyboardGrabOwner = nullptr;
};

} // namespace tochinese
