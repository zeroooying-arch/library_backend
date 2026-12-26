#ifndef READERWINDOW_H
#define READERWINDOW_H

#include <QWidget>

class ApiClient;
class MyBorrowPage;
class QLabel;

class ReaderWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ReaderWindow(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refreshUser();

signals:
    void logoutRequested();

private:
    ApiClient *m_apiClient;
    QLabel *m_welcomeLabel;
    MyBorrowPage *m_myBorrowPage;
};

#endif // READERWINDOW_H
