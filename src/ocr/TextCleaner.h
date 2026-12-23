#pragma once

#include <QString>

namespace tochinese {

class TextCleaner {
public:
    // Cleans OCR output and joins soft-wrapped English lines while keeping
    // paragraph breaks and code/terminal indentation intact.
    static QString cleanOcrEnglish(const QString& raw);
};

} // namespace tochinese
