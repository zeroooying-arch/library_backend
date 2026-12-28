#ifndef BORROWMANAGEPAGE_H
#define BORROWMANAGEPAGE_H

#include <QJsonArray>
#include <QPointer>
#include <QPushButton>
#include <QWidget>

class ApiClient;
class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkReply;
class QTableWidget;

class BorrowManagePage : public QWidget
{
    Q_OBJECT

public:
    explicit BorrowManagePage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

signals:
    void bookReturned();

private:
    void loadRecords(int page);
    void handleRecordsReply(QNetworkReply *reply);
    void fillTable(const QJsonArray &items);
    void returnRecord(int borrowId, const QString &readerText,
                      const QString &bookTitle,
                      QPointer<QPushButton> button);
    void handleReturnReply(QNetworkReply *reply,
                           QPointer<QPushButton> button);

    ApiClient *m_apiClient;
    QLineEdit *m_keywordEdit;
    QComboBox *m_statusCombo;
    QPushButton *m_searchButton;
    QPushButton *m_resetButton;
    QPushButton *m_refreshButton;
    QTableWidget *m_recordTable;
    QLabel *m_summaryLabel;
    QPushButton *m_prevButton;
    QPushButton *m_nextButton;
    QLabel *m_pageLabel;
    int m_currentPage = 1;
    int m_pageSize = 10;
    int m_total = 0;
    int m_totalPages = 0;
};

#endif // BORROWMANAGEPAGE_H
