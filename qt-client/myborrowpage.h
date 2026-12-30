#ifndef MYBORROWPAGE_H
#define MYBORROWPAGE_H

#include <QPointer>
#include <QPushButton>
#include <QWidget>

class ApiClient;
class QComboBox;
class QJsonArray;
class QLabel;
class QNetworkReply;
class QTableWidget;

class MyBorrowPage : public QWidget
{
    Q_OBJECT

public:
    explicit MyBorrowPage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void loadRecords(int page);
    void handleRecordsReply(QNetworkReply *reply);
    void fillTable(const QJsonArray &items);
    void updateDueReminder(const QJsonArray &items);
    void setDueReminderText(const QString &text, const QString &state);
    void renewRecord(int borrowId, QPointer<QPushButton> button);
    void handleRenewReply(QNetworkReply *reply,
                          QPointer<QPushButton> button);

    ApiClient *m_apiClient;
    QComboBox *m_statusCombo;
    QPushButton *m_refreshButton;
    QTableWidget *m_recordTable;
    QLabel *m_dueReminderLabel;
    QLabel *m_summaryLabel;
    QPushButton *m_prevButton;
    QPushButton *m_nextButton;
    QLabel *m_pageLabel;
    int m_currentPage = 1;
    int m_pageSize = 10;
    int m_total = 0;
    int m_totalPages = 0;
};

#endif // MYBORROWPAGE_H
