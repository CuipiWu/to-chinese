#pragma once

#include <QString>

namespace tochinese {

class ThemeManager {
public:
    static QString popupStyleSheet(const QString& themeName, int fontSizePt);
};

} // namespace tochinese
