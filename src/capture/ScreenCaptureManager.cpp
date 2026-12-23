#include "capture/ScreenCaptureManager.h"

#include "capture/CaptureOverlay.h"

#include <QCursor>
#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>

namespace tochinese {

ScreenCaptureManager::ScreenCaptureManager(QObject* parent)
    : QObject(parent) {}

ScreenCaptureManager::~ScreenCaptureManager() {
    cleanupOverlays();
}

void ScreenCaptureManager::startCapture() {
    if (isCapturing()) {
        return;
    }

    const QList<QScreen*> screens = QGuiApplication::screens();
    if (screens.isEmpty()) {
        emit cancelled();
        return;
    }

    // Grab each monitor independently BEFORE showing any overlay window.
    // On Qt 6 / X11, screen->grabWindow(0) captures that specific screen cleanly
    // without multi-monitor virtual desktop coordinate offset issues.
    QVector<QPair<QScreen*, QPixmap>> shots;
    shots.reserve(screens.size());
    for (QScreen* screen : screens) {
        if (!screen) {
            continue;
        }
        QPixmap pm = screen->grabWindow(0);
        if (!pm.isNull()) {
            shots.append({screen, std::move(pm)});
        }
    }

    if (shots.isEmpty()) {
        emit cancelled();
        return;
    }

    const QPoint cursorPos = QCursor::pos();
    CaptureOverlay* cursorOverlay = nullptr;

    for (const auto& pair : shots) {
        QScreen* screen = pair.first;
        const QPixmap& shot = pair.second;

        auto* overlay = new CaptureOverlay(screen, shot);
        connect(overlay, &CaptureOverlay::regionCaptured, this,
                [this](const QImage& img, const QPoint& anchor) {
                    cleanupOverlays();
                    emit captured(img, anchor);
                });
        connect(overlay, &CaptureOverlay::selectionCancelled, this, [this]() {
            cleanupOverlays();
            emit cancelled();
        });

        overlay->show();
        overlay->raise();
        m_overlays.append(overlay);

        if (screen->geometry().contains(cursorPos)) {
            cursorOverlay = overlay;
        }
    }

    // Grab keyboard on one overlay so ESC always cancels even across monitors
    // when X11BypassWindowManagerHint is used.
    m_keyboardGrabOwner = cursorOverlay ? cursorOverlay : m_overlays.first();
    if (m_keyboardGrabOwner) {
        m_keyboardGrabOwner->activateWindow();
        m_keyboardGrabOwner->setFocus();
        m_keyboardGrabOwner->grabKeyboard();
    }
}

void ScreenCaptureManager::cancelCapture() {
    if (!isCapturing()) {
        return;
    }
    cleanupOverlays();
    emit cancelled();
}

void ScreenCaptureManager::cleanupOverlays() {
    if (m_keyboardGrabOwner) {
        m_keyboardGrabOwner->releaseKeyboard();
        m_keyboardGrabOwner = nullptr;
    }
    for (CaptureOverlay* overlay : m_overlays) {
        if (overlay) {
            overlay->hide();
            overlay->deleteLater();
        }
    }
    m_overlays.clear();
}

} // namespace tochinese
