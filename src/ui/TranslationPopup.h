#pragma once

#include "config/AppConfig.h"

#include <QElapsedTimer>
#include <QPoint>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSlider;

namespace tochinese {

class TranslationPopup : public QWidget {
    Q_OBJECT

public:
    explicit TranslationPopup(const UiConfig& uiConfig, QWidget* parent = nullptr);
    ~TranslationPopup() override = default;

    void positionNear(const QPoint& globalAnchor);

    void setSourceText(const QString& text);
    void setTranslatedText(const QString& text);
    void setStatusBadge(const QString& badgeText);
    void setLoadingMessage(const QString& message);
    void setErrorMessage(const QString& message);

    QString sourceText() const;
    QString translatedText() const;
    UiConfig currentUiConfig() const { return m_uiConfig; }

signals:
    void copyTranslationRequested(const QString& text);
    void retranslateRequested(const QString& editedSourceText);
    void uiConfigChanged(const UiConfig& updatedConfig);
    void popupClosed();

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUi();
    void applyThemeAndFont();
    void applyOpacity(double opacity);
    void updateThemeButtonText();

    UiConfig m_uiConfig;
    bool m_pinned = false;
    bool m_dragging = false;
    QPoint m_dragOffset;
    QElapsedTimer m_shownTimer;

    QWidget* m_container = nullptr;
    QWidget* m_headerBar = nullptr;
    QLabel* m_badgeLabel = nullptr;
    QPushButton* m_pinButton = nullptr;
    QPushButton* m_themeButton = nullptr;
    QPushButton* m_closeButton = nullptr;

    QPlainTextEdit* m_sourceEdit = nullptr;
    QPlainTextEdit* m_targetEdit = nullptr;

    QPushButton* m_copyButton = nullptr;
    QPushButton* m_retranslateButton = nullptr;
    QPushButton* m_fontMinusButton = nullptr;
    QPushButton* m_fontPlusButton = nullptr;
    QSlider* m_opacitySlider = nullptr;
    QLabel* m_opacityLabel = nullptr;
};

} // namespace tochinese
