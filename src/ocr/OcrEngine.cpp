#include "ocr/OcrEngine.h"

#include "ocr/ImagePreprocessor.h"
#include "ocr/TextCleaner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>

namespace tochinese {

OcrEngine::OcrEngine(QObject* parent)
    : QObject(parent) {}

OcrEngine::~OcrEngine() {
    cancel();
}

void OcrEngine::cancel() {
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
            m_process->waitForFinished(300);
        }
        m_process->deleteLater();
        m_process = nullptr;
    }
}

QString OcrEngine::resolveTessdataDir(const OcrConfig& config) {
    const QString langFile = config.language + QStringLiteral(".traineddata");

    // 1. User-configured directory
    if (!config.tessdataDir.isEmpty() && QFileInfo::exists(QDir(config.tessdataDir).filePath(langFile))) {
        return config.tessdataDir;
    }

    // 2. Bundled offline tessdata inside installed .deb package
    const QString bundledInstalled = QStringLiteral(TO_CHINESE_DATA_DIR "/tessdata");
    if (QFileInfo::exists(QDir(bundledInstalled).filePath(langFile))) {
        return bundledInstalled;
    }

    // 3. Local dev build directory (../assets/tessdata relative to binary)
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString devTessdata = QDir(appDir).filePath(QStringLiteral("../assets/tessdata"));
    if (QFileInfo::exists(QDir(devTessdata).filePath(langFile))) {
        return QDir(devTessdata).canonicalPath();
    }

    // 4. Empty => let system tesseract use its default tessdata path
    return {};
}

void OcrEngine::recognize(const QImage& image, const OcrConfig& config) {
    cancel();

    if (image.isNull()) {
        emit failed(QStringLiteral("截图为空，无法识别。"));
        return;
    }

    const QImage prepared = ImagePreprocessor::preprocess(image, config);
    const QByteArray pngBytes = ImagePreprocessor::encodePngInMemory(prepared);
    if (pngBytes.isEmpty()) {
        emit failed(QStringLiteral("内存图像编码失败。"));
        return;
    }

    auto* proc = new QProcess(this);
    m_process = proc;

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString tessdataDir = resolveTessdataDir(config);
    if (!tessdataDir.isEmpty()) {
        env.insert(QStringLiteral("TESSDATA_PREFIX"), tessdataDir);
    }
    // Keep Tesseract memory and thread footprint modest for fast short-lived runs.
    env.insert(QStringLiteral("OMP_THREAD_LIMIT"), QStringLiteral("2"));
    proc->setProcessEnvironment(env);

    QStringList args;
    args << QStringLiteral("stdin")
         << QStringLiteral("stdout")
         << QStringLiteral("-l") << (config.language.isEmpty() ? QStringLiteral("eng") : config.language)
         << QStringLiteral("--oem") << QStringLiteral("1")
         << QStringLiteral("--psm") << QString::number(config.psm);

    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError err) {
        if (proc != m_process) {
            return;
        }
        QString msg;
        if (err == QProcess::FailedToStart) {
            msg = QStringLiteral("未找到 tesseract 可执行文件，请先安装：sudo apt install tesseract-ocr tesseract-ocr-eng");
        } else {
            msg = QStringLiteral("OCR 进程运行异常：%1").arg(proc->errorString());
        }
        m_process = nullptr;
        proc->deleteLater();
        emit failed(msg);
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc](int exitCode, QProcess::ExitStatus exitStatus) {
                if (proc != m_process) {
                    proc->deleteLater();
                    return;
                }
                const QByteArray outBytes = proc->readAllStandardOutput();
                const QByteArray errBytes = proc->readAllStandardError();
                m_process = nullptr;
                proc->deleteLater();

                if (exitStatus != QProcess::NormalExit || exitCode != 0) {
                    const QString errStr = QString::fromUtf8(errBytes).trimmed();
                    emit failed(QStringLiteral("OCR 识别失败 (exit %1): %2")
                                    .arg(exitCode)
                                    .arg(errStr.isEmpty() ? QStringLiteral("未知错误") : errStr));
                    return;
                }

                const QString cleaned = TextCleaner::cleanOcrEnglish(QString::fromUtf8(outBytes));
                if (cleaned.isEmpty()) {
                    emit failed(QStringLiteral("未识别到有效英文文本，请尝试重新框选清晰区域。"));
                    return;
                }
                emit finished(cleaned);
            });

    const QString program = config.tesseractPath.isEmpty() ? QStringLiteral("tesseract") : config.tesseractPath;
    proc->start(program, args, QIODevice::ReadWrite);
    if (proc->waitForStarted(2000)) {
        proc->write(pngBytes);
        proc->closeWriteChannel();
    }
}

} // namespace tochinese
