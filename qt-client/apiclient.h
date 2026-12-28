#ifndef APICLIENT_H
#define APICLIENT_H

#include <QJsonObject>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

class ApiClient : public QObject
{
    Q_OBJECT

public:
    explicit ApiClient(QObject *parent = nullptr);

    void setBaseUrl(const QString &baseUrl);
    QString baseUrl() const;

    bool isLoggedIn() const;
    QString token() const;
    QJsonObject currentUser() const;
    QString role() const;

    void login(const QString &username, const QString &password);
    void clearSession();

    QNetworkReply *get(const QString &path);
    QNetworkReply *post(const QString &path, const QJsonObject &body);
    QNetworkReply *put(const QString &path, const QJsonObject &body);
    QNetworkReply *del(const QString &path);

    static bool isUnauthorized(QNetworkReply *reply);

signals:
    void loginSucceeded(const QJsonObject &user);
    void loginFailed(const QString &message);
    void sessionExpired();

private:
    QNetworkRequest makeRequest(const QString &path) const;
    void watchAuth(QNetworkReply *reply);
    void handleLoginReply(QNetworkReply *reply);

    QNetworkAccessManager *m_manager;
    QString m_baseUrl;
    QString m_token;
    QJsonObject m_user;
};

#endif // APICLIENT_H
