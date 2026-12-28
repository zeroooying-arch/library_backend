#ifndef PROFILEDIALOG_H
#define PROFILEDIALOG_H

#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>

class ApiClient;
class QLabel;
class QLineEdit;
class QNetworkReply;
class QPushButton;

class ProfileDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProfileDialog(ApiClient *apiClient, QWidget *parent = nullptr);
    bool passwordChanged() const;

private:
    void loadProfile();
    void loadReaderTypes();
    void handleProfileReply(QNetworkReply *reply);
    void handleReaderTypesReply(QNetworkReply *reply);
    void changePassword();
    void handlePasswordReply(QNetworkReply *reply);
    void updateProfileLabels();
    void updateRulesLabel();
    void setPasswordBusy(bool busy);

    ApiClient *m_apiClient;
    QJsonObject m_user;
    QJsonArray m_readerTypes;
    bool m_rulesLoaded = false;
    bool m_rulesFailed = false;
    bool m_passwordChanged = false;

    QLabel *m_usernameLabel;
    QLabel *m_nameLabel;
    QLabel *m_roleLabel;
    QLabel *m_typeLabel;
    QLabel *m_phoneLabel;
    QLabel *m_emailLabel;
    QLabel *m_statusLabel;
    QLabel *m_createdLabel;
    QLabel *m_loadStatusLabel;
    QLabel *m_ruleLabel;
    QLineEdit *m_oldPasswordEdit;
    QLineEdit *m_newPasswordEdit;
    QLineEdit *m_confirmPasswordEdit;
    QPushButton *m_changeButton;
    QPushButton *m_closeButton;
};

#endif // PROFILEDIALOG_H
