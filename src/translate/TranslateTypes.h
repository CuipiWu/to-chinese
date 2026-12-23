#pragma once

#include <QString>

namespace tochinese {

struct TranslateResult {
    QString sourceText;
    QString translatedText;
    QString engineId;
    QString engineDisplayName;
    bool isOfflineFallback = false;
};

} // namespace tochinese
