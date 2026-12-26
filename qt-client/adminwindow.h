#ifndef ADMINWINDOW_H
#define ADMINWINDOW_H

#include <QWidget>

class ApiClient;
class BookManagePage;
class CategoryManagePage;
class QLabel;

class AdminWindow : public QWidget
{
    Q_OBJECT

public:
    explicit AdminWindow(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refreshUser();

signals:
    void logoutRequested();

private:
    ApiClient *m_apiClient;
    QLabel *m_welcomeLabel;
    BookManagePage *m_bookManagePage;
    CategoryManagePage *m_categoryManagePage;
};

#endif // ADMINWINDOW_H
