#ifndef ADMINWINDOW_H
#define ADMINWINDOW_H

#include <QWidget>

class ApiClient;
class BookManagePage;
class BorrowManagePage;
class CategoryManagePage;
class OverdueManagePage;
class QLabel;
class ReaderManagePage;
class StatisticsPage;

class AdminWindow : public QWidget
{
    Q_OBJECT

public:
    explicit AdminWindow(ApiClient *apiClient, QWidget *parent = nullptr);
    void reloadData();

public slots:
    void refreshUser();

signals:
    void logoutRequested();
    void passwordChanged();

private:
    ApiClient *m_apiClient;
    QLabel *m_welcomeLabel;
    BookManagePage *m_bookManagePage;
    CategoryManagePage *m_categoryManagePage;
    BorrowManagePage *m_borrowManagePage;
    ReaderManagePage *m_readerManagePage;
    OverdueManagePage *m_overdueManagePage;
    StatisticsPage *m_statisticsPage;
};

#endif // ADMINWINDOW_H
