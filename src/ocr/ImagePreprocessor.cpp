#include "ocr/ImagePreprocessor.h"

#include <QBuffer>
#include <QColor>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tochinese {

QImage ImagePreprocessor::preprocess(const QImage& input, const OcrConfig& config) {
    if (input.isNull()) {
        return {};
    }

    const QImage rgb = input.convertToFormat(QImage::Format_RGB32);
    const int w = rgb.width();
    const int h = rgb.height();

    // 1. Analyze background luminance on the original color image
    std::uint64_t lumaSum = 0;
    std::uint64_t sampleCount = 0;
    const int stepX = std::max(1, w / 64);
    const int stepY = std::max(1, h / 64);

    for (int y = 0; y < h; y += stepY) {
        const auto* scan = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        for (int x = 0; x < w; x += stepX) {
            const QRgb pixel = scan[x];
            // Standard Rec. 601 luma
            const int luma = (qRed(pixel) * 299 + qGreen(pixel) * 587 + qBlue(pixel) * 114) / 1000;
            lumaSum += luma;
            ++sampleCount;
        }
    }
    const double meanLuma = sampleCount > 0 ? static_cast<double>(lumaSum) / static_cast<double>(sampleCount) : 255.0;
    const bool isDarkBackground = (meanLuma < 125.0);

    // 2. Color-aware binarization to preserve colored text (red errors, green comments, cyan identifiers)
    // Tesseract reads dark-text on pure white background best.
    QImage processed(w, h, QImage::Format_Grayscale8);

    for (int y = 0; y < h; ++y) {
        const auto* srcLine = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        uchar* dstLine = processed.scanLine(y);

        for (int x = 0; x < w; ++x) {
            const QRgb pixel = srcLine[x];
            const int r = qRed(pixel);
            const int g = qGreen(pixel);
            const int b = qBlue(pixel);

            // Compute standard perceptual luminance
            const int luma = (r * 299 + g * 587 + b * 114) / 1000;

            // Compute color saturation: max(RGB) - min(RGB)
            const int maxC = std::max({r, g, b});
            const int minC = std::min({r, g, b});
            const int chroma = maxC - minC;

            if (isDarkBackground && config.autoInvertDark) {
                // Dark background (terminal / IDE):
                // Background pixels: dark and low chroma -> map to pure white (255)
                // Text pixels:
                // - White/gray text: high luma
                // - Red error text: r is prominent (chroma > 45, r > 110)
                // - Green comment text: g is prominent (chroma > 40, g > 90)
                // - Cyan/blue/yellow syntax text: prominent chroma
                const bool isColoredText = (chroma > 38 && maxC > 85);
                const bool isBrightText = (luma > 110);

                if (isColoredText || isBrightText) {
                    // Map foreground text to dark ink (30) on white background
                    dstLine[x] = 20;
                } else {
                    dstLine[x] = 255;
                }
            } else {
                // Light background (web, document, PDF):
                // Red errors or green text on white/gray paper:
                // Colored text has lower luma than white paper or noticeable chroma.
                const bool isLightBg = (luma > 210 && chroma < 35);
                if (isLightBg) {
                    dstLine[x] = 255;
                } else {
                    // Dark ink or colored text on white paper
                    dstLine[x] = static_cast<uchar>(std::clamp(luma, 0, 160));
                }
            }
        }
    }

    // 3. Upscale small crops so Tesseract's LSTM has enough stroke height
    if (config.upscaleSmallImage && (h < 140 || w < 260)) {
        const int factor = h < 60 ? 3 : 2;
        processed = processed.scaled(w * factor, h * factor,
                                     Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    // 4. Clean white padding border around crop (Tesseract boundary detection)
    constexpr int kPad = 16;
    QImage padded(processed.width() + kPad * 2, processed.height() + kPad * 2, QImage::Format_Grayscale8);
    padded.fill(255);
    {
        QPainter p(&padded);
        p.drawImage(kPad, kPad, processed);
    }
    return padded;
}

QByteArray ImagePreprocessor::encodePngInMemory(const QImage& image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

} // namespace tochinese
