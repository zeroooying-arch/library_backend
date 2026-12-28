#ifndef READEREDITDIALOG_H
#define READEREDITDIALOG_H

#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>

class ApiClient;
class QComboBox;
class QLineEdit;
class QNetworkReply;
class QPushButton;

class ReaderEditDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ReaderEditDialog(ApiClient *apiClient,
                              const QJsonArray &readerTypes,
                              const QJsonObject &reader,
                              QWidget *parent = nullptr);

private:
    void saveReader();
    void handleSaveReply(QNetworkReply *reply);
    void restoreSaveButton();

    ApiClient *m_apiClient;
    QJsonArray m_readerTypes;
    QJsonObject m_reader;
    bool m_isEdit;
    int m_userId;
    QLineEdit *m_usernameEdit;
    QLineEdit *m_passwordEdit;
    QLineEdit *m_confirmPasswordEdit;
    QLineEdit *m_realNameEdit;
    QComboBox *m_readerTypeCombo;
    QLineEdit *m_phoneEdit;
    QLineEdit *m_emailEdit;
    QPushButton *m_saveButton;
};

#endif // READEREDITDIALOG_H
