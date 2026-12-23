#pragma once

#include "config/AppConfig.h"

#include <QByteArray>
#include <QImage>

namespace tochinese {

class ImagePreprocessor {
public:
    // Prepares a cropped screenshot in RAM for optimal Tesseract accuracy on
    // web pages, PDFs, code editors, and dark-theme terminals.
    static QImage preprocess(const QImage& input, const OcrConfig& config);

    // Encodes image to PNG purely in memory (zero disk writes).
    static QByteArray encodePngInMemory(const QImage& image);
};

} // namespace tochinese
