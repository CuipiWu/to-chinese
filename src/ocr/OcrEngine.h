#pragma once

#include "config/AppConfig.h"

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>

namespace tochinese {

// Runs Tesseract asynchronously via QProcess using stdin->stdout pipes.
// Benefits:
// 1. ZERO temporary files written to disk.
// 2. ZERO persistent OCR memory in the main process (OS frees RAM immediately on exit).
class OcrEngine : public QObject {
    Q_OBJECT

public:
    explicit OcrEngine(QObject* parent = nullptr);
    ~OcrEngine() override;

    void recognize(const QImage& image, const OcrConfig& config);
    void cancel();

signals:
    void finished(const QString& text);
    void failed(const QString& errorMessage);

private:
    static QString resolveTessdataDir(const OcrConfig& config);

    QPointer<QProcess> m_process;
};

} // namespace tochinese
