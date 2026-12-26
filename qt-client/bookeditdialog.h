#ifndef BOOKEDITDIALOG_H
#define BOOKEDITDIALOG_H

#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>

class ApiClient;
class QComboBox;
class QLineEdit;
class QNetworkReply;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class BookEditDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BookEditDialog(ApiClient *apiClient,
                            const QJsonArray &categories,
                            const QJsonObject &book,
                            QWidget *parent = nullptr);

private:
    void saveBook();
    void handleSaveReply(QNetworkReply *reply);

    ApiClient *m_apiClient;
    bool m_isEdit;
    int m_bookId;
    QLineEdit *m_titleEdit;
    QLineEdit *m_authorEdit;
    QLineEdit *m_isbnEdit;
    QComboBox *m_categoryCombo;
    QLineEdit *m_publisherEdit;
    QLineEdit *m_publishDateEdit;
    QLineEdit *m_priceEdit;
    QSpinBox *m_totalStockSpin;
    QComboBox *m_statusCombo;
    QPlainTextEdit *m_descriptionEdit;
    QPushButton *m_saveButton;
};

#endif // BOOKEDITDIALOG_H
