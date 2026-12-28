#ifndef MYOVERDUEPAGE_H
#define MYOVERDUEPAGE_H

#include <QJsonArray>
#include <QWidget>

class ApiClient;
class QLabel;
class QNetworkReply;
class QPushButton;
class QTableWidget;

class MyOverduePage : public QWidget
{
    Q_OBJECT

public:
    explicit MyOverduePage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void loadRecords();
    void handleRecordsReply(QNetworkReply *reply);
    void fillTable(const QJsonArray &items);

    ApiClient *m_apiClient;
    QPushButton *m_refreshButton;
    QTableWidget *m_recordTable;
    QLabel *m_summaryLabel;
};

#endif // MYOVERDUEPAGE_H
