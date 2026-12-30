#ifndef STATISTICSPAGE_H
#define STATISTICSPAGE_H

#include <QString>
#include <QWidget>

class ApiClient;
class HorizontalBarChart;
class QComboBox;
class QLabel;
class QNetworkReply;
class QPushButton;
class QTableWidget;
class VerticalBarChart;

class StatisticsPage : public QWidget
{
    Q_OBJECT

public:
    explicit StatisticsPage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void handleOverviewReply(QNetworkReply *reply);
    void handleTrendReply(QNetworkReply *reply);
    void handleCategoryReply(QNetworkReply *reply);
    void handlePopularReply(QNetworkReply *reply);
    void finishRequest();
    void clearOverview();

    ApiClient *m_apiClient;
    QComboBox *m_periodCombo;
    QPushButton *m_refreshButton;
    QLabel *m_bookCountValue;
    QLabel *m_totalStockValue;
    QLabel *m_availableStockValue;
    QLabel *m_currentBorrowsValue;
    QLabel *m_readerCountValue;
    QLabel *m_overdueCountValue;
    QTableWidget *m_trendTable;
    QTableWidget *m_categoryTable;
    QTableWidget *m_popularTable;
    VerticalBarChart *m_trendChart;
    HorizontalBarChart *m_categoryChart;
    HorizontalBarChart *m_popularChart;
    int m_pendingRequests;
    QString m_pendingError;
    bool m_refreshing;
};

#endif // STATISTICSPAGE_H
