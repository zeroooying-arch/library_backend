#include "apiclient.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

ApiClient::ApiClient(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
    , m_baseUrl(QStringLiteral("http://127.0.0.1:8000"))
{
}

void ApiClient::setBaseUrl(const QString &baseUrl)
{
    m_baseUrl = baseUrl.trimmed();
    while (m_baseUrl.endsWith(QLatin1Char('/')))
        m_baseUrl.chop(1);
}

QString ApiClient::baseUrl() const
{
    return m_baseUrl;
}

bool ApiClient::isLoggedIn() const
{
    return !m_token.isEmpty();
}

QString ApiClient::token() const
{
    return m_token;
}

QJsonObject ApiClient::currentUser() const
{
    return m_user;
}

QString ApiClient::role() const
{
    return m_user.value(QStringLiteral("role")).toString();
}

void ApiClient::clearSession()
{
    m_token.clear();
    m_user = QJsonObject();
}

void ApiClient::login(const QString &username, const QString &password)
{
    clearSession();

    QJsonObject body;
    body.insert(QStringLiteral("username"), username);
    body.insert(QStringLiteral("password"), password);

    QNetworkReply *reply = post(QStringLiteral("/api/auth/login"), body);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        handleLoginReply(reply);
    });
}

QNetworkReply *ApiClient::get(const QString &path)
{
    QNetworkReply *reply = m_manager->get(makeRequest(path));
    watchAuth(reply);
    return reply;
}

QNetworkReply *ApiClient::post(const QString &path, const QJsonObject &body)
{
    QNetworkReply *reply = m_manager->post(
        makeRequest(path), QJsonDocument(body).toJson(QJsonDocument::Compact));
    watchAuth(reply);
    return reply;
}

QNetworkReply *ApiClient::put(const QString &path, const QJsonObject &body)
{
    QNetworkReply *reply = m_manager->put(
        makeRequest(path), QJsonDocument(body).toJson(QJsonDocument::Compact));
    watchAuth(reply);
    return reply;
}

QNetworkReply *ApiClient::del(const QString &path)
{
    QNetworkReply *reply = m_manager->deleteResource(makeRequest(path));
    watchAuth(reply);
    return reply;
}

bool ApiClient::isUnauthorized(QNetworkReply *reply)
{
    return reply
           && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()
                  == 401;
}

void ApiClient::watchAuth(QNetworkReply *reply)
{
    if (!reply)
        return;

    // All authenticated requests go through this single monitor. It runs
    // before the page-level reply handler because it is connected first.
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (!isUnauthorized(reply) || m_token.isEmpty())
            return;

        // Clear first so the other pending replies do not emit the same
        // signal again, then let MainWindow bring the login page back.
        clearSession();
        emit sessionExpired();
    });
}

QNetworkRequest ApiClient::makeRequest(const QString &path) const
{
    const QString normalizedPath = path.startsWith(QLatin1Char('/'))
                                       ? path
                                       : QLatin1Char('/') + path;

    QNetworkRequest request(QUrl(m_baseUrl + normalizedPath));
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");

    if (!m_token.isEmpty()) {
        QByteArray authorization = "Bearer ";
        authorization += m_token.toUtf8();
        request.setRawHeader("Authorization", authorization);
    }

    return request;
}

void ApiClient::handleLoginReply(QNetworkReply *reply)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (status == 0) {
        emit loginFailed(QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                             .arg(reply->errorString()));
        reply->deleteLater();
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response = document.isObject()
                                     ? document.object()
                                     : QJsonObject();
    const QString serverMessage = response.value(QStringLiteral("message")).toString();

    if (status != 200) {
        if (status == 401)
            clearSession();

        emit loginFailed(serverMessage.isEmpty()
                             ? QStringLiteral("登录失败（HTTP %1）").arg(status)
                             : serverMessage);
        reply->deleteLater();
        return;
    }

    if (parseError.error != QJsonParseError::NoError) {
        emit loginFailed(QStringLiteral("服务器返回的数据格式不正确"));
        reply->deleteLater();
        return;
    }

    const int businessCode = response.value(QStringLiteral("code")).toInt(-1);
    const QJsonObject data = response.value(QStringLiteral("data")).toObject();
    const QString token = data.value(QStringLiteral("token")).toString();
    const QJsonObject user = data.value(QStringLiteral("user")).toObject();

    if (businessCode != 200 || token.isEmpty() || user.isEmpty()) {
        emit loginFailed(serverMessage.isEmpty()
                             ? QStringLiteral("登录响应格式不正确")
                             : serverMessage);
        reply->deleteLater();
        return;
    }

    m_token = token;
    m_user = user;
    emit loginSucceeded(m_user);
    reply->deleteLater();
}
