#include "translate/TranslationManager.h"

#include "translate/OfflineDict.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <memory>

namespace tochinese {

TranslationManager::TranslationManager(QObject* parent)
    : QObject(parent) {}

TranslationManager::~TranslationManager() {
    cancel();
    releaseIdleResources();
}

QNetworkAccessManager* TranslationManager::ensureNetworkManager() {
    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
    }
    return m_nam;
}

void TranslationManager::releaseIdleResources() {
    if (m_activeReply || m_activeProcess) {
        return;
    }
    if (m_nam) {
        m_nam->clearAccessCache();
        m_nam->clearConnectionCache();
        m_nam->deleteLater();
        m_nam = nullptr;
    }
}

void TranslationManager::cancel() {
    ++m_requestId;
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
    if (m_activeProcess) {
        m_activeProcess->disconnect(this);
        if (m_activeProcess->state() != QProcess::NotRunning) {
            m_activeProcess->kill();
            m_activeProcess->waitForFinished(300);
        }
        m_activeProcess->deleteLater();
        m_activeProcess = nullptr;
    }
    m_pendingEngines.clear();
    m_errorTrail.clear();
}

QString TranslationManager::displayNameForEngine(const QString& engineId) {
    if (engineId == QStringLiteral("youdao")) return QStringLiteral("有道云翻译");
    if (engineId == QStringLiteral("glm")) return QStringLiteral("GLM-4.7-Flash");
    if (engineId == QStringLiteral("free_bing")) return QStringLiteral("Bing 免费翻译");
    if (engineId == QStringLiteral("free_mymemory")) return QStringLiteral("MyMemory 免费");
    if (engineId == QStringLiteral("free_google")) return QStringLiteral("Google 免费");
    if (engineId == QStringLiteral("local_llm")) return QStringLiteral("本地大模型");
    if (engineId == QStringLiteral("offline")) return QStringLiteral("离线本地兜底");
    return engineId;
}

QStringList TranslationManager::buildEngineQueue(const TranslateConfig& config) const {
    if (config.preferredEngine != QStringLiteral("auto") && !config.preferredEngine.isEmpty()) {
        QStringList queue;
        queue.append(config.preferredEngine);
        // Still keep offline fallback as last resort if user forced an online engine
        if (config.preferredEngine != QStringLiteral("offline")) {
            queue.append(QStringLiteral("offline"));
        }
        return queue;
    }
    QStringList queue = config.fallbackOrder;
    if (!queue.contains(QStringLiteral("offline"))) {
        queue.append(QStringLiteral("offline"));
    }
    return queue;
}

void TranslationManager::translate(const QString& englishText, const TranslateConfig& config) {
    cancel();

    const QString trimmed = englishText.trimmed();
    if (trimmed.isEmpty()) {
        emit failed(QStringLiteral("待翻译内容为空。"));
        return;
    }

    const quint64 reqId = m_requestId;
    m_currentSource = trimmed;
    m_currentConfig = config;
    m_pendingEngines = buildEngineQueue(config);
    m_errorTrail.clear();

    tryNextEngine(reqId);
}

void TranslationManager::tryNextEngine(quint64 reqId) {
    if (reqId != m_requestId) {
        return;
    }
    if (m_pendingEngines.isEmpty()) {
        const QString details = m_errorTrail.isEmpty()
                                    ? QStringLiteral("无可用翻译引擎。")
                                    : m_errorTrail.join(QStringLiteral("；"));
        emit failed(QStringLiteral("所有翻译引擎均不可用：%1").arg(details));
        return;
    }

    const QString engineId = m_pendingEngines.takeFirst();

    if (engineId == QStringLiteral("youdao")) {
        const QString appKey = m_currentConfig.youdao.appKey.trimmed();
        const QString appSecret = m_currentConfig.youdao.appSecret.trimmed();
        if (!m_currentConfig.youdao.enabled || appKey.isEmpty() || appSecret.isEmpty()) {
            if (m_currentConfig.preferredEngine == QStringLiteral("youdao")) {
                m_errorTrail.append(QStringLiteral("有道云未配置 app_key 或 app_secret"));
            }
            tryNextEngine(reqId);
            return;
        }
        emit statusChanged(QStringLiteral("正在调用 %1...").arg(displayNameForEngine(engineId)));
        runYoudao(reqId);
        return;
    }

    if (engineId == QStringLiteral("glm")) {
        QString key = m_currentConfig.glm.apiKey.trimmed();
        if (key.isEmpty()) {
            key = qEnvironmentVariable("BIGMODEL_API_KEY").trimmed();
        }
        if (key.isEmpty()) {
            key = qEnvironmentVariable("GLM_API_KEY").trimmed();
        }
        if (!m_currentConfig.glm.enabled || key.isEmpty()) {
            if (m_currentConfig.preferredEngine == QStringLiteral("glm")) {
                m_errorTrail.append(QStringLiteral("GLM 未配置 api_key"));
            }
            tryNextEngine(reqId);
            return;
        }
        emit statusChanged(QStringLiteral("正在调用 %1...").arg(displayNameForEngine(engineId)));
        runGlmOrOpenAi(reqId,
                       engineId,
                       m_currentConfig.glm.apiUrl,
                       m_currentConfig.glm.model,
                       key,
                       m_currentConfig.glm.disableThinking,
                       m_currentConfig.glm.stream,
                       m_currentConfig.glm.timeoutMs);
        return;
    }

    if (engineId == QStringLiteral("free_bing")) {
        emit statusChanged(QStringLiteral("正在调用 %1...").arg(displayNameForEngine(engineId)));
        runFreeBing(reqId, true);
        return;
    }

    if (engineId == QStringLiteral("free_mymemory")) {
        if (m_currentSource.size() > 480) {
            tryNextEngine(reqId);
            return;
        }
        emit statusChanged(QStringLiteral("正在调用 %1...").arg(displayNameForEngine(engineId)));
        runFreeMyMemory(reqId);
        return;
    }

    if (engineId == QStringLiteral("free_google")) {
        emit statusChanged(QStringLiteral("正在调用 %1...").arg(displayNameForEngine(engineId)));
        runFreeGoogle(reqId);
        return;
    }

    if (engineId == QStringLiteral("local_llm")) {
        const bool forced = (m_currentConfig.preferredEngine == QStringLiteral("local_llm"));
        if (!m_currentConfig.localLlm.enabled && !forced) {
            tryNextEngine(reqId);
            return;
        }
        emit statusChanged(QStringLiteral("正在调用 %1...").arg(displayNameForEngine(engineId)));
        runGlmOrOpenAi(reqId,
                       engineId,
                       m_currentConfig.localLlm.apiUrl,
                       m_currentConfig.localLlm.model,
                       m_currentConfig.localLlm.apiKey,
                       false,
                       true,
                       m_currentConfig.localLlm.timeoutMs);
        return;
    }

    if (engineId == QStringLiteral("offline")) {
        emit statusChanged(QStringLiteral("正在使用本地离线兜底..."));
        runOfflineFallback(reqId);
        return;
    }

    tryNextEngine(reqId);
}

void TranslationManager::finishSuccess(quint64 reqId, const QString& engineId, const QString& text, bool offline) {
    if (reqId != m_requestId) {
        return;
    }
    TranslateResult res;
    res.sourceText = m_currentSource;
    res.translatedText = text.trimmed();
    res.engineId = engineId;
    res.engineDisplayName = displayNameForEngine(engineId);
    res.isOfflineFallback = offline;
    emit finished(res);
}

void TranslationManager::recordFailureAndContinue(quint64 reqId, const QString& engineId, const QString& reason) {
    if (reqId != m_requestId) {
        return;
    }
    m_errorTrail.append(QStringLiteral("%1: %2").arg(displayNameForEngine(engineId), reason));
    tryNextEngine(reqId);
}

static QString youdaoTruncate(const QString& q) {
    const int len = q.size();
    if (len <= 20) {
        return q;
    }
    return q.left(10) + QString::number(len) + q.right(10);
}

void TranslationManager::runYoudao(quint64 reqId) {
    const QString appKey = m_currentConfig.youdao.appKey.trimmed();
    const QString appSecret = m_currentConfig.youdao.appSecret.trimmed();
    const QString q = m_currentSource;
    const QString salt = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString curtime = QString::number(QDateTime::currentSecsSinceEpoch());

    // v3 sign = sha256(appKey + truncate(q) + salt + curtime + appSecret)
    const QString signStr = appKey + youdaoTruncate(q) + salt + curtime + appSecret;
    const QByteArray sign = QCryptographicHash::hash(signStr.toUtf8(), QCryptographicHash::Sha256).toHex().toLower();

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), q);
    query.addQueryItem(QStringLiteral("from"), QStringLiteral("auto"));
    query.addQueryItem(QStringLiteral("to"), QStringLiteral("zh-CHS"));
    query.addQueryItem(QStringLiteral("appKey"), appKey);
    query.addQueryItem(QStringLiteral("salt"), salt);
    query.addQueryItem(QStringLiteral("sign"), QString::fromLatin1(sign));
    query.addQueryItem(QStringLiteral("signType"), QStringLiteral("v3"));
    query.addQueryItem(QStringLiteral("curtime"), curtime);

    const QByteArray postData = query.toString(QUrl::FullyEncoded).toUtf8();

    QNetworkRequest req{QUrl(m_currentConfig.youdao.apiUrl)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    req.setTransferTimeout(m_currentConfig.youdao.timeoutMs);

    QNetworkReply* reply = ensureNetworkManager()->post(req, postData);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reqId, reply]() {
        if (reply == m_activeReply) {
            m_activeReply = nullptr;
        }
        const QNetworkReply::NetworkError err = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (reqId != m_requestId) {
            return;
        }
        if (err != QNetworkReply::NoError) {
            recordFailureAndContinue(reqId, QStringLiteral("youdao"), errStr);
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        const QJsonObject root = doc.object();
        const QString errorCode = root.value(QStringLiteral("errorCode")).toString();

        if (errorCode != QStringLiteral("0")) {
            QString detail = QStringLiteral("错误代码 %1").arg(errorCode);
            if (errorCode == QStringLiteral("108")) detail += QStringLiteral(" (appKey 无效)");
            else if (errorCode == QStringLiteral("202")) detail += QStringLiteral(" (签名检验失败)");
            else if (errorCode == QStringLiteral("110")) detail += QStringLiteral(" (无相关服务的访问权限)");
            else if (errorCode == QStringLiteral("411")) detail += QStringLiteral(" (访问频率受限)");
            recordFailureAndContinue(reqId, QStringLiteral("youdao"), detail);
            return;
        }

        const QJsonArray translationArr = root.value(QStringLiteral("translation")).toArray();
        QString resultText;
        for (const QJsonValue& val : translationArr) {
            if (!resultText.isEmpty()) resultText.append(QLatin1Char('\n'));
            resultText.append(val.toString());
        }

        if (resultText.trimmed().isEmpty()) {
            recordFailureAndContinue(reqId, QStringLiteral("youdao"), QStringLiteral("返回译文为空"));
            return;
        }

        finishSuccess(reqId, QStringLiteral("youdao"), resultText, false);
    });
}

void TranslationManager::runGlmOrOpenAi(quint64 reqId,
                                        const QString& engineId,
                                        const QString& apiUrl,
                                        const QString& model,
                                        const QString& apiKey,
                                        bool disableThinking,
                                        bool stream,
                                        int timeoutMs) {
    QNetworkRequest req{QUrl(apiUrl)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (!apiKey.isEmpty()) {
        req.setRawHeader("Authorization", QByteArray("Bearer ") + apiKey.toUtf8());
    }
    req.setTransferTimeout(timeoutMs);

    QJsonArray messages;
    messages.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("system")},
        {QStringLiteral("content"),
         QStringLiteral("You are a concise technical and general English-to-Simplified-Chinese translator. "
                        "Translate the user's English text into accurate, natural Simplified Chinese. "
                        "Keep code identifiers, commands, file paths, and API names intact. "
                        "Output ONLY the Chinese translation with no extra explanation or markdown fences.")}
    });
    messages.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), m_currentSource}
    });

    QJsonObject body;
    body.insert(QStringLiteral("model"), model);
    body.insert(QStringLiteral("messages"), messages);
    body.insert(QStringLiteral("temperature"), 0.1);
    body.insert(QStringLiteral("stream"), stream);
    if (disableThinking) {
        body.insert(QStringLiteral("thinking"), QJsonObject{{QStringLiteral("type"), QStringLiteral("disabled")}});
    }

    QNetworkReply* reply = ensureNetworkManager()->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    m_activeReply = reply;

    auto sseBuffer = std::make_shared<QByteArray>();
    auto accumulated = std::make_shared<QString>();
    const QString label = displayNameForEngine(engineId);

    if (stream) {
        connect(reply, &QNetworkReply::readyRead, this, [this, reqId, reply, sseBuffer, accumulated, label]() {
            if (reqId != m_requestId || reply != m_activeReply) {
                return;
            }
            sseBuffer->append(reply->readAll());
            int newlineIdx = -1;
            while ((newlineIdx = sseBuffer->indexOf('\n')) != -1) {
                QByteArray line = sseBuffer->left(newlineIdx).trimmed();
                sseBuffer->remove(0, newlineIdx + 1);
                if (!line.startsWith("data:")) {
                    continue;
                }
                const QByteArray payload = line.mid(5).trimmed();
                if (payload.isEmpty() || payload == "[DONE]") {
                    continue;
                }
                const QJsonDocument doc = QJsonDocument::fromJson(payload);
                const QJsonArray choices = doc.object().value(QStringLiteral("choices")).toArray();
                if (choices.isEmpty()) {
                    continue;
                }
                const QJsonObject delta = choices.first().toObject().value(QStringLiteral("delta")).toObject();
                const QString piece = delta.value(QStringLiteral("content")).toString();
                if (!piece.isEmpty()) {
                    accumulated->append(piece);
                    emit partialResult(*accumulated, label);
                }
            }
        });
    }

    connect(reply, &QNetworkReply::finished, this,
            [this, reqId, reply, engineId, stream, sseBuffer, accumulated]() {
                if (reply == m_activeReply) {
                    m_activeReply = nullptr;
                }
                const QNetworkReply::NetworkError netErr = reply->error();
                const QString errStr = reply->errorString();
                const QByteArray remaining = reply->readAll();
                const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                reply->deleteLater();

                if (reqId != m_requestId) {
                    return;
                }

                if (netErr != QNetworkReply::NoError) {
                    recordFailureAndContinue(reqId, engineId,
                                             QStringLiteral("HTTP %1 / %2").arg(httpStatus).arg(errStr));
                    return;
                }

                if (stream) {
                    // Drain any trailing SSE line
                    sseBuffer->append(remaining);
                    const QList<QByteArray> lines = sseBuffer->split('\n');
                    for (QByteArray line : lines) {
                        line = line.trimmed();
                        if (!line.startsWith("data:")) continue;
                        const QByteArray payload = line.mid(5).trimmed();
                        if (payload.isEmpty() || payload == "[DONE]") continue;
                        const QJsonDocument doc = QJsonDocument::fromJson(payload);
                        const QJsonArray choices = doc.object().value(QStringLiteral("choices")).toArray();
                        if (!choices.isEmpty()) {
                            const QString piece = choices.first().toObject()
                                                      .value(QStringLiteral("delta")).toObject()
                                                      .value(QStringLiteral("content")).toString();
                            if (!piece.isEmpty()) {
                                accumulated->append(piece);
                            }
                        }
                    }

                    // Some endpoints may still return plain JSON even when stream=true
                    if (accumulated->trimmed().isEmpty()) {
                        const QJsonDocument doc = QJsonDocument::fromJson(*sseBuffer);
                        const QJsonArray choices = doc.object().value(QStringLiteral("choices")).toArray();
                        if (!choices.isEmpty()) {
                            *accumulated = choices.first().toObject()
                                               .value(QStringLiteral("message")).toObject()
                                               .value(QStringLiteral("content")).toString();
                        }
                    }

                    if (accumulated->trimmed().isEmpty()) {
                        recordFailureAndContinue(reqId, engineId, QStringLiteral("返回内容为空"));
                        return;
                    }
                    finishSuccess(reqId, engineId, *accumulated, engineId == QStringLiteral("local_llm"));
                } else {
                    const QJsonDocument doc = QJsonDocument::fromJson(remaining);
                    const QJsonArray choices = doc.object().value(QStringLiteral("choices")).toArray();
                    const QString text = choices.isEmpty()
                                             ? QString()
                                             : choices.first().toObject()
                                                   .value(QStringLiteral("message")).toObject()
                                                   .value(QStringLiteral("content")).toString();
                    if (text.trimmed().isEmpty()) {
                        recordFailureAndContinue(reqId, engineId, QStringLiteral("解析译文为空"));
                        return;
                    }
                    finishSuccess(reqId, engineId, text, engineId == QStringLiteral("local_llm"));
                }
            });
}

void TranslationManager::runFreeBing(quint64 reqId, bool allowTokenRefresh) {
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (m_bingAuthToken.isEmpty() || !m_bingTokenExpiry.isValid() || now >= m_bingTokenExpiry) {
        QNetworkRequest tokenReq(QUrl(QStringLiteral("https://edge.microsoft.com/translate/auth")));
        tokenReq.setRawHeader("User-Agent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36");
        tokenReq.setTransferTimeout(m_currentConfig.networkTimeoutMs);

        QNetworkReply* tokenReply = ensureNetworkManager()->get(tokenReq);
        m_activeReply = tokenReply;
        connect(tokenReply, &QNetworkReply::finished, this, [this, reqId, tokenReply]() {
            if (tokenReply == m_activeReply) {
                m_activeReply = nullptr;
            }
            const QNetworkReply::NetworkError err = tokenReply->error();
            const QString errStr = tokenReply->errorString();
            const QString token = QString::fromUtf8(tokenReply->readAll()).trimmed();
            tokenReply->deleteLater();

            if (reqId != m_requestId) {
                return;
            }
            if (err != QNetworkReply::NoError || token.isEmpty()) {
                recordFailureAndContinue(reqId, QStringLiteral("free_bing"),
                                         QStringLiteral("获取令牌失败 (%1)").arg(errStr));
                return;
            }
            m_bingAuthToken = token;
            m_bingTokenExpiry = QDateTime::currentDateTimeUtc().addSecs(480);
            runFreeBing(reqId, false);
        });
        return;
    }

    QUrl url(QStringLiteral("https://api-edge.cognitive.microsofttranslator.com/translate"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("from"), QStringLiteral("en"));
    query.addQueryItem(QStringLiteral("to"), QStringLiteral("zh-Hans"));
    query.addQueryItem(QStringLiteral("api-version"), QStringLiteral("3.0"));
    url.setQuery(query);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + m_bingAuthToken.toUtf8());
    req.setRawHeader("User-Agent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36");
    req.setTransferTimeout(m_currentConfig.networkTimeoutMs);

    QJsonArray body;
    body.append(QJsonObject{{QStringLiteral("Text"), m_currentSource}});

    QNetworkReply* reply = ensureNetworkManager()->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reqId, reply, allowTokenRefresh]() {
        if (reply == m_activeReply) {
            m_activeReply = nullptr;
        }
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QNetworkReply::NetworkError err = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (reqId != m_requestId) {
            return;
        }

        if (httpStatus == 401 && allowTokenRefresh) {
            m_bingAuthToken.clear();
            runFreeBing(reqId, false);
            return;
        }

        if (err != QNetworkReply::NoError) {
            recordFailureAndContinue(reqId, QStringLiteral("free_bing"), errStr);
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        const QJsonArray arr = doc.array();
        if (!arr.isEmpty()) {
            const QJsonArray translations = arr.first().toObject().value(QStringLiteral("translations")).toArray();
            if (!translations.isEmpty()) {
                const QString text = translations.first().toObject().value(QStringLiteral("text")).toString();
                if (!text.trimmed().isEmpty()) {
                    finishSuccess(reqId, QStringLiteral("free_bing"), text, false);
                    return;
                }
            }
        }
        recordFailureAndContinue(reqId, QStringLiteral("free_bing"), QStringLiteral("返回格式解析失败"));
    });
}

void TranslationManager::runFreeMyMemory(quint64 reqId) {
    QUrl url(QStringLiteral("https://api.mymemory.translated.net/get"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), m_currentSource);
    query.addQueryItem(QStringLiteral("langpair"), QStringLiteral("en|zh-CN"));
    url.setQuery(query);

    QNetworkRequest req(url);
    req.setTransferTimeout(m_currentConfig.networkTimeoutMs);

    QNetworkReply* reply = ensureNetworkManager()->get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reqId, reply]() {
        if (reply == m_activeReply) {
            m_activeReply = nullptr;
        }
        const QNetworkReply::NetworkError err = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (reqId != m_requestId) {
            return;
        }
        if (err != QNetworkReply::NoError) {
            recordFailureAndContinue(reqId, QStringLiteral("free_mymemory"), errStr);
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        const QString text = doc.object()
                                 .value(QStringLiteral("responseData")).toObject()
                                 .value(QStringLiteral("translatedText")).toString();
        if (text.trimmed().isEmpty()) {
            recordFailureAndContinue(reqId, QStringLiteral("free_mymemory"), QStringLiteral("返回译文为空"));
            return;
        }
        finishSuccess(reqId, QStringLiteral("free_mymemory"), text, false);
    });
}

void TranslationManager::runFreeGoogle(quint64 reqId) {
    QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
    query.addQueryItem(QStringLiteral("sl"), QStringLiteral("en"));
    query.addQueryItem(QStringLiteral("tl"), QStringLiteral("zh-CN"));
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
    query.addQueryItem(QStringLiteral("q"), m_currentSource);
    url.setQuery(query);

    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36");
    req.setTransferTimeout(m_currentConfig.networkTimeoutMs);

    QNetworkReply* reply = ensureNetworkManager()->get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reqId, reply]() {
        if (reply == m_activeReply) {
            m_activeReply = nullptr;
        }
        const QNetworkReply::NetworkError err = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (reqId != m_requestId) {
            return;
        }
        if (err != QNetworkReply::NoError) {
            recordFailureAndContinue(reqId, QStringLiteral("free_google"), errStr);
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        const QJsonArray outer = doc.array();
        QString translated;
        if (!outer.isEmpty()) {
            const QJsonArray segments = outer.first().toArray();
            for (const QJsonValue& seg : segments) {
                const QJsonArray segArr = seg.toArray();
                if (!segArr.isEmpty()) {
                    translated.append(segArr.first().toString());
                }
            }
        }
        if (translated.trimmed().isEmpty()) {
            recordFailureAndContinue(reqId, QStringLiteral("free_google"), QStringLiteral("返回译文为空"));
            return;
        }
        finishSuccess(reqId, QStringLiteral("free_google"), translated, false);
    });
}

void TranslationManager::runOfflineFallback(quint64 reqId) {
    // 1. If user configured a custom offline CLI translator (e.g. argos-translate-cli / python script), run it as child process
    QString customCmd = m_currentConfig.offline.customCommand.trimmed();
    if (customCmd.isEmpty()) {
        const QString argos = QStandardPaths::findExecutable(QStringLiteral("argos-translate-cli"));
        if (!argos.isEmpty()) {
            customCmd = QStringLiteral("%1 --from-lang en --to-lang zh").arg(argos);
        }
    }

    if (!customCmd.isEmpty()) {
        auto* proc = new QProcess(this);
        m_activeProcess = proc;

        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                [this, reqId, proc](int exitCode, QProcess::ExitStatus status) {
                    if (proc == m_activeProcess) {
                        m_activeProcess = nullptr;
                    }
                    const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
                    proc->deleteLater();

                    if (reqId != m_requestId) {
                        return;
                    }
                    if (status == QProcess::NormalExit && exitCode == 0 && !out.isEmpty()) {
                        finishSuccess(reqId, QStringLiteral("offline"), out, true);
                        return;
                    }
                    // Fall through to built-in offline dictionary
                    const QString dictRes = OfflineDict::translateOffline(
                        m_currentSource, m_currentConfig.offline.dictPath);
                    if (!dictRes.isEmpty()) {
                        finishSuccess(reqId, QStringLiteral("offline"), dictRes, true);
                    } else {
                        recordFailureAndContinue(reqId, QStringLiteral("offline"),
                                                 QStringLiteral("本地离线命令和内置词典均未命中"));
                    }
                });

        connect(proc, &QProcess::errorOccurred, this, [this, reqId, proc](QProcess::ProcessError) {
            if (proc == m_activeProcess) {
                m_activeProcess = nullptr;
            }
            proc->deleteLater();
            if (reqId != m_requestId) return;
            const QString dictRes = OfflineDict::translateOffline(
                m_currentSource, m_currentConfig.offline.dictPath);
            if (!dictRes.isEmpty()) {
                finishSuccess(reqId, QStringLiteral("offline"), dictRes, true);
            } else {
                recordFailureAndContinue(reqId, QStringLiteral("offline"), QStringLiteral("离线翻译启动失败"));
            }
        });

        proc->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), customCmd}, QIODevice::ReadWrite);
        if (proc->waitForStarted(1500)) {
            proc->write(m_currentSource.toUtf8());
            proc->closeWriteChannel();
        }
        return;
    }

    // 2. Built-in zero-idle-RAM offline dictionary fallback
    const QString dictRes = OfflineDict::translateOffline(m_currentSource, m_currentConfig.offline.dictPath);
    if (!dictRes.isEmpty()) {
        finishSuccess(reqId, QStringLiteral("offline"), dictRes, true);
        return;
    }

    recordFailureAndContinue(reqId, QStringLiteral("offline"),
                             QStringLiteral("内置离线词典未命中（可联网或开启本地 Ollama 模型获得整句翻译）"));
}

} // namespace tochinese
