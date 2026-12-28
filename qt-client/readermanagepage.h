#ifndef READERMANAGEPAGE_H
#define READERMANAGEPAGE_H

#include <QJsonArray>
#include <QPointer>
#include <QWidget>

class ApiClient;
class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkReply;
class QPushButton;
class QTableWidget;

class ReaderManagePage : public QWidget
{
    Q_OBJECT

public:
    explicit ReaderManagePage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void loadReaderTypes();
    void handleReaderTypesReply(QNetworkReply *reply);
    void loadReaders(int page);
    void handleReadersReply(QNetworkReply *reply);
    void fillTable(const QJsonArray &readers);
    void updatePaging();
    void openAddReader();
    void editReader(int readerId, QPointer<QPushButton> button);
    void handleReaderDetailReply(QNetworkReply *reply,
                                 QPointer<QPushButton> button);
    void toggleReaderStatus(int readerId,
                            const QString &name,
                            const QString &currentStatus,
                            QPointer<QPushButton> button);
    void handleStatusReply(QNetworkReply *reply,
                           const QString &successText,
                           QPointer<QPushButton> button,
                           const QString &originalText);
    void resetPassword(int readerId,
                       const QString &name,
                       const QString &username,
                       QPointer<QPushButton> button);
    void handleResetReply(QNetworkReply *reply,
                          const QString &readerName,
                          const QString &newPassword,
                          QPointer<QPushButton> button);

    ApiClient *m_apiClient;
    QJsonArray m_readerTypes;
    QLineEdit *m_keywordEdit;
    QComboBox *m_typeCombo;
    QComboBox *m_statusCombo;
    QTableWidget *m_table;
    QLabel *m_summaryLabel;
    QPushButton *m_prevButton;
    QPushButton *m_nextButton;
    QLabel *m_pageLabel;
    int m_currentPage;
    int m_pageSize;
    int m_total;
    int m_totalPages;
};

#endif // READERMANAGEPAGE_H
