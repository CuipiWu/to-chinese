#include "ui/ThemeManager.h"

namespace tochinese {

QString ThemeManager::popupStyleSheet(const QString& themeName, int fontSizePt) {
    const bool dark = (themeName.toLower() != QStringLiteral("light"));

    if (dark) {
        return QStringLiteral(R"(
QWidget#PopupContainer {
    background-color: #181B22;
    border: 1px solid #303746;
    border-radius: 10px;
}
QWidget#HeaderBar, QWidget#FooterBar {
    background-color: #202530;
    border: none;
}
QWidget#HeaderBar {
    border-top-left-radius: 10px;
    border-top-right-radius: 10px;
    border-bottom: 1px solid #2D3340;
}
QWidget#FooterBar {
    border-bottom-left-radius: 10px;
    border-bottom-right-radius: 10px;
    border-top: 1px solid #2D3340;
}
QLabel#TitleLabel {
    color: #E2E8F0;
    font-weight: 600;
    font-size: 12px;
}
QLabel#BadgeLabel {
    color: #93C5FD;
    background-color: #1E293B;
    border: 1px solid #334155;
    border-radius: 4px;
    padding: 1px 6px;
    font-size: 11px;
}
QLabel#SectionLabel {
    color: #94A3B8;
    font-size: 11px;
    font-weight: 600;
}
QLabel#FooterLabel {
    color: #94A3B8;
    font-size: 11px;
}
QPlainTextEdit {
    background-color: #11141A;
    color: #F1F5F9;
    border: 1px solid #2A303C;
    border-radius: 6px;
    padding: 6px;
    font-size: %1pt;
    selection-background-color: #2563EB;
    selection-color: #FFFFFF;
}
QPlainTextEdit:focus {
    border: 1px solid #3B82F6;
}
QPushButton {
    background-color: #262C38;
    color: #E2E8F0;
    border: 1px solid #363E4F;
    border-radius: 5px;
    padding: 3px 8px;
    font-size: 11px;
}
QPushButton:hover {
    background-color: #333C4D;
}
QPushButton:pressed {
    background-color: #1D222C;
}
QPushButton:checked {
    background-color: #2563EB;
    border-color: #3B82F6;
    color: #FFFFFF;
}
QPushButton#PrimaryButton {
    background-color: #2563EB;
    border-color: #3B82F6;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#PrimaryButton:hover {
    background-color: #1D4ED8;
}
QPushButton#CloseButton {
    background-color: transparent;
    border: none;
    color: #94A3B8;
    font-size: 14px;
    font-weight: bold;
    padding: 2px 6px;
}
QPushButton#CloseButton:hover {
    background-color: #DC2626;
    color: #FFFFFF;
}
QSlider::groove:horizontal {
    height: 4px;
    background: #334155;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    background: #60A5FA;
    width: 12px;
    margin: -4px 0;
    border-radius: 6px;
}
)").arg(fontSizePt);
    }

    // Light theme
    return QStringLiteral(R"(
QWidget#PopupContainer {
    background-color: #FFFFFF;
    border: 1px solid #CBD5E1;
    border-radius: 10px;
}
QWidget#HeaderBar, QWidget#FooterBar {
    background-color: #F8FAFC;
    border: none;
}
QWidget#HeaderBar {
    border-top-left-radius: 10px;
    border-top-right-radius: 10px;
    border-bottom: 1px solid #E2E8F0;
}
QWidget#FooterBar {
    border-bottom-left-radius: 10px;
    border-bottom-right-radius: 10px;
    border-top: 1px solid #E2E8F0;
}
QLabel#TitleLabel {
    color: #0F172A;
    font-weight: 600;
    font-size: 12px;
}
QLabel#BadgeLabel {
    color: #1D4ED8;
    background-color: #EFF6FF;
    border: 1px solid #BFDBFE;
    border-radius: 4px;
    padding: 1px 6px;
    font-size: 11px;
}
QLabel#SectionLabel {
    color: #475569;
    font-size: 11px;
    font-weight: 600;
}
QLabel#FooterLabel {
    color: #475569;
    font-size: 11px;
}
QPlainTextEdit {
    background-color: #F8FAFC;
    color: #0F172A;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 6px;
    font-size: %1pt;
    selection-background-color: #3B82F6;
    selection-color: #FFFFFF;
}
QPlainTextEdit:focus {
    border: 1px solid #2563EB;
}
QPushButton {
    background-color: #F1F5F9;
    color: #1E293B;
    border: 1px solid #CBD5E1;
    border-radius: 5px;
    padding: 3px 8px;
    font-size: 11px;
}
QPushButton:hover {
    background-color: #E2E8F0;
}
QPushButton:pressed {
    background-color: #CBD5E1;
}
QPushButton:checked {
    background-color: #2563EB;
    border-color: #2563EB;
    color: #FFFFFF;
}
QPushButton#PrimaryButton {
    background-color: #2563EB;
    border-color: #2563EB;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#PrimaryButton:hover {
    background-color: #1D4ED8;
}
QPushButton#CloseButton {
    background-color: transparent;
    border: none;
    color: #64748B;
    font-size: 14px;
    font-weight: bold;
    padding: 2px 6px;
}
QPushButton#CloseButton:hover {
    background-color: #EF4444;
    color: #FFFFFF;
}
QSlider::groove:horizontal {
    height: 4px;
    background: #CBD5E1;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    background: #2563EB;
    width: 12px;
    margin: -4px 0;
    border-radius: 6px;
}
)").arg(fontSizePt);
}

} // namespace tochinese
