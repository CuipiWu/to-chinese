#include "ui/TranslationPopup.h"

#include "ui/ThemeManager.h"

#include <QCloseEvent>
#include <QCursor>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QSizeGrip>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace tochinese {

TranslationPopup::TranslationPopup(const UiConfig& uiConfig, QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool),
      m_uiConfig(uiConfig) {
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_DeleteOnClose, true);
    setMinimumSize(320, 230);
    resize(m_uiConfig.popupWidth, m_uiConfig.popupHeight);

    setupUi();
    applyThemeAndFont();
    applyOpacity(m_uiConfig.opacity);
    m_shownTimer.start();
}

void TranslationPopup::setupUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    m_container = new QWidget(this);
    m_container->setObjectName(QStringLiteral("PopupContainer"));
    rootLayout->addWidget(m_container);

    auto* mainLayout = new QVBoxLayout(m_container);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // Header bar (draggable)
    m_headerBar = new QWidget(m_container);
    m_headerBar->setObjectName(QStringLiteral("HeaderBar"));
    m_headerBar->setFixedHeight(34);
    m_headerBar->installEventFilter(this);

    auto* headerLayout = new QHBoxLayout(m_headerBar);
    headerLayout->setContentsMargins(10, 4, 6, 4);
    headerLayout->setSpacing(6);

    auto* titleLabel = new QLabel(QStringLiteral("英译中"), m_headerBar);
    titleLabel->setObjectName(QStringLiteral("TitleLabel"));
    headerLayout->addWidget(titleLabel);

    m_badgeLabel = new QLabel(QStringLiteral("准备中"), m_headerBar);
    m_badgeLabel->setObjectName(QStringLiteral("BadgeLabel"));
    headerLayout->addWidget(m_badgeLabel);

    headerLayout->addStretch();

    m_pinButton = new QPushButton(QStringLiteral("固定"), m_headerBar);
    m_pinButton->setCheckable(true);
    m_pinButton->setToolTip(QStringLiteral("固定窗口（点击外部不自动关闭）"));
    connect(m_pinButton, &QPushButton::toggled, this, [this](bool checked) {
        m_pinned = checked;
    });
    headerLayout->addWidget(m_pinButton);

    m_themeButton = new QPushButton(m_headerBar);
    m_themeButton->setToolTip(QStringLiteral("切换暗色 / 亮色主题"));
    updateThemeButtonText();
    connect(m_themeButton, &QPushButton::clicked, this, [this]() {
        m_uiConfig.theme = (m_uiConfig.theme.toLower() == QStringLiteral("light"))
                               ? QStringLiteral("dark")
                               : QStringLiteral("light");
        updateThemeButtonText();
        applyThemeAndFont();
        emit uiConfigChanged(m_uiConfig);
    });
    headerLayout->addWidget(m_themeButton);

    m_closeButton = new QPushButton(QStringLiteral("×"), m_headerBar);
    m_closeButton->setObjectName(QStringLiteral("CloseButton"));
    m_closeButton->setToolTip(QStringLiteral("关闭 (ESC)"));
    connect(m_closeButton, &QPushButton::clicked, this, &QWidget::close);
    headerLayout->addWidget(m_closeButton);

    mainLayout->addWidget(m_headerBar);

    // Body area: English Source + Chinese Translation
    auto* bodyWidget = new QWidget(m_container);
    auto* bodyLayout = new QVBoxLayout(bodyWidget);
    bodyLayout->setContentsMargins(10, 8, 10, 8);
    bodyLayout->setSpacing(6);

    auto* srcHeader = new QHBoxLayout();
    auto* srcLabel = new QLabel(QStringLiteral("英文原文（可编辑，Ctrl+Enter 重译）"), bodyWidget);
    srcLabel->setObjectName(QStringLiteral("SectionLabel"));
    srcHeader->addWidget(srcLabel);
    srcHeader->addStretch();

    m_retranslateButton = new QPushButton(QStringLiteral("重译"), bodyWidget);
    connect(m_retranslateButton, &QPushButton::clicked, this, [this]() {
        emit retranslateRequested(m_sourceEdit->toPlainText().trimmed());
    });
    srcHeader->addWidget(m_retranslateButton);
    bodyLayout->addLayout(srcHeader);

    m_sourceEdit = new QPlainTextEdit(bodyWidget);
    m_sourceEdit->setPlaceholderText(QStringLiteral("识别到的英文将显示在此处..."));
    m_sourceEdit->setMaximumHeight(110);
    m_sourceEdit->installEventFilter(this);
    bodyLayout->addWidget(m_sourceEdit, 2);

    auto* tgtLabel = new QLabel(QStringLiteral("中文译文"), bodyWidget);
    tgtLabel->setObjectName(QStringLiteral("SectionLabel"));
    bodyLayout->addWidget(tgtLabel);

    m_targetEdit = new QPlainTextEdit(bodyWidget);
    m_targetEdit->setReadOnly(true);
    m_targetEdit->setPlaceholderText(QStringLiteral("翻译结果将显示在此处..."));
    bodyLayout->addWidget(m_targetEdit, 3);

    mainLayout->addWidget(bodyWidget, 1);

    // Footer bar: Copy + Font size + Opacity slider + Resize grip
    auto* footerBar = new QWidget(m_container);
    footerBar->setObjectName(QStringLiteral("FooterBar"));
    footerBar->setFixedHeight(36);

    auto* footerLayout = new QHBoxLayout(footerBar);
    footerLayout->setContentsMargins(10, 4, 6, 4);
    footerLayout->setSpacing(6);

    m_copyButton = new QPushButton(QStringLiteral("复制译文"), footerBar);
    m_copyButton->setObjectName(QStringLiteral("PrimaryButton"));
    connect(m_copyButton, &QPushButton::clicked, this, [this]() {
        const QString text = m_targetEdit->toPlainText().trimmed();
        if (text.isEmpty()) {
            return;
        }
        emit copyTranslationRequested(text);
        m_copyButton->setText(QStringLiteral("已复制 ✓"));
        QTimer::singleShot(1400, m_copyButton, [btn = m_copyButton]() {
            btn->setText(QStringLiteral("复制译文"));
        });
    });
    footerLayout->addWidget(m_copyButton);

    m_fontMinusButton = new QPushButton(QStringLiteral("A-"), footerBar);
    m_fontMinusButton->setFixedWidth(28);
    m_fontMinusButton->setToolTip(QStringLiteral("减小字号"));
    connect(m_fontMinusButton, &QPushButton::clicked, this, [this]() {
        if (m_uiConfig.fontSize > 9) {
            --m_uiConfig.fontSize;
            applyThemeAndFont();
            emit uiConfigChanged(m_uiConfig);
        }
    });
    footerLayout->addWidget(m_fontMinusButton);

    m_fontPlusButton = new QPushButton(QStringLiteral("A+"), footerBar);
    m_fontPlusButton->setFixedWidth(28);
    m_fontPlusButton->setToolTip(QStringLiteral("增大字号"));
    connect(m_fontPlusButton, &QPushButton::clicked, this, [this]() {
        if (m_uiConfig.fontSize < 24) {
            ++m_uiConfig.fontSize;
            applyThemeAndFont();
            emit uiConfigChanged(m_uiConfig);
        }
    });
    footerLayout->addWidget(m_fontPlusButton);

    footerLayout->addStretch();

    m_opacityLabel = new QLabel(footerBar);
    m_opacityLabel->setObjectName(QStringLiteral("FooterLabel"));
    footerLayout->addWidget(m_opacityLabel);

    m_opacitySlider = new QSlider(Qt::Horizontal, footerBar);
    m_opacitySlider->setRange(50, 100);
    m_opacitySlider->setFixedWidth(74);
    m_opacitySlider->setToolTip(QStringLiteral("调节窗口透明度"));
    m_opacitySlider->setValue(static_cast<int>(std::round(m_uiConfig.opacity * 100.0)));
    connect(m_opacitySlider, &QSlider::valueChanged, this, [this](int val) {
        m_uiConfig.opacity = val / 100.0;
        applyOpacity(m_uiConfig.opacity);
        emit uiConfigChanged(m_uiConfig);
    });
    footerLayout->addWidget(m_opacitySlider);

    auto* grip = new QSizeGrip(footerBar);
    grip->setFixedSize(14, 14);
    footerLayout->addWidget(grip, 0, Qt::AlignBottom | Qt::AlignRight);

    mainLayout->addWidget(footerBar);
}

void TranslationPopup::applyThemeAndFont() {
    setStyleSheet(ThemeManager::popupStyleSheet(m_uiConfig.theme, m_uiConfig.fontSize));
}

void TranslationPopup::applyOpacity(double opacity) {
    const double clamped = qBound(0.50, opacity, 1.0);
    setWindowOpacity(clamped);
    if (m_opacityLabel) {
        m_opacityLabel->setText(QStringLiteral("%1%").arg(static_cast<int>(std::round(clamped * 100.0))));
    }
}

void TranslationPopup::updateThemeButtonText() {
    if (!m_themeButton) return;
    const bool isLight = (m_uiConfig.theme.toLower() == QStringLiteral("light"));
    m_themeButton->setText(isLight ? QStringLiteral("暗色") : QStringLiteral("亮色"));
}

void TranslationPopup::positionNear(const QPoint& globalAnchor) {
    QScreen* screen = QGuiApplication::screenAt(globalAnchor);
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    const QRect bounds = screen ? screen->geometry().adjusted(12, 36, -12, -16) : QRect(0, 0, 1920, 1080);

    int x = globalAnchor.x() + 14;
    int y = globalAnchor.y() + 14;

    if (x + width() > bounds.right()) {
        x = globalAnchor.x() - width() - 14;
    }
    if (y + height() > bounds.bottom()) {
        y = globalAnchor.y() - height() - 14;
    }

    x = qBound(bounds.left(), x, std::max(bounds.left(), bounds.right() - width()));
    y = qBound(bounds.top(), y, std::max(bounds.top(), bounds.bottom() - height()));

    move(x, y);
    m_shownTimer.restart();
}

void TranslationPopup::setSourceText(const QString& text) {
    m_sourceEdit->setPlainText(text);
}

void TranslationPopup::setTranslatedText(const QString& text) {
    m_targetEdit->setPlainText(text);
}

void TranslationPopup::setStatusBadge(const QString& badgeText) {
    m_badgeLabel->setText(badgeText);
}

void TranslationPopup::setLoadingMessage(const QString& message) {
    m_badgeLabel->setText(QStringLiteral("处理中"));
    m_targetEdit->setPlainText(message);
}

void TranslationPopup::setErrorMessage(const QString& message) {
    m_badgeLabel->setText(QStringLiteral("提示"));
    m_targetEdit->setPlainText(message);
}

QString TranslationPopup::sourceText() const {
    return m_sourceEdit->toPlainText();
}

QString TranslationPopup::translatedText() const {
    return m_targetEdit->toPlainText();
}

bool TranslationPopup::event(QEvent* event) {
    if (event->type() == QEvent::WindowDeactivate) {
        // Avoid premature close right after overlay closes or while dragging
        if (!m_pinned && m_uiConfig.autoCloseOnFocusLoss && !m_dragging && m_shownTimer.elapsed() > 350) {
            close();
        }
    }
    return QWidget::event(event);
}

bool TranslationPopup::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_headerBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragOffset = me->globalPosition().toPoint() - frameGeometry().topLeft();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove && m_dragging) {
            auto* me = static_cast<QMouseEvent*>(event);
            move(me->globalPosition().toPoint() - m_dragOffset);
            return true;
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_dragging = false;
            return true;
        }
    } else if (watched == m_sourceEdit && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if ((ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) &&
            (ke->modifiers() & Qt::ControlModifier)) {
            emit retranslateRequested(m_sourceEdit->toPlainText().trimmed());
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void TranslationPopup::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void TranslationPopup::closeEvent(QCloseEvent* event) {
    // Remember resized popup dimensions
    if (width() != m_uiConfig.popupWidth || height() != m_uiConfig.popupHeight) {
        m_uiConfig.popupWidth = width();
        m_uiConfig.popupHeight = height();
        emit uiConfigChanged(m_uiConfig);
    }
    emit popupClosed();
    QWidget::closeEvent(event);
}

} // namespace tochinese
