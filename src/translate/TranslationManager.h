#pragma once

#include "config/AppConfig.h"
#include "translate/TranslateTypes.h"

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;

namespace tochinese {

class TranslationManager : public QObject {
    Q_OBJECT

public:
    explicit TranslationManager(QObject* parent = nullptr);
    ~TranslationManager() override;

    void translate(const QString& englishText, const TranslateConfig& config);
    void cancel();

    // Frees QNetworkAccessManager & cached buffers when idle to keep RSS minimal.
    void releaseIdleResources();

    static QString displayNameForEngine(const QString& engineId);

signals:
    void statusChanged(const QString& statusText);
    void partialResult(const QString& partialTranslatedText, const QString& engineDisplayName);
    void finished(const TranslateResult& result);
    void failed(const QString& errorMessage);

private:
    QNetworkAccessManager* ensureNetworkManager();
    QStringList buildEngineQueue(const TranslateConfig& config) const;

    void tryNextEngine(quint64 reqId);
    void runYoudao(quint64 reqId);
    void runGlmOrOpenAi(quint64 reqId,
                        const QString& engineId,
                        const QString& apiUrl,
                        const QString& model,
                        const QString& apiKey,
                        bool disableThinking,
                        bool stream,
                        int timeoutMs);
    void runFreeBing(quint64 reqId, bool allowTokenRefresh = true);
    void runFreeMyMemory(quint64 reqId);
    void runFreeGoogle(quint64 reqId);
    void runOfflineFallback(quint64 reqId);

    void finishSuccess(quint64 reqId, const QString& engineId, const QString& text, bool offline);
    void recordFailureAndContinue(quint64 reqId, const QString& engineId, const QString& reason);

    QNetworkAccessManager* m_nam = nullptr;
    QPointer<QNetworkReply> m_activeReply;
    QPointer<QProcess> m_activeProcess;

    quint64 m_requestId = 0;
    QString m_currentSource;
    TranslateConfig m_currentConfig;
    QStringList m_pendingEngines;
    QStringList m_errorTrail;

    // Short-lived cached Bing Edge auth token (valid ~10 min)
    QString m_bingAuthToken;
    QDateTime m_bingTokenExpiry;
};

} // namespace tochinese
