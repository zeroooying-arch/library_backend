#ifndef READERWINDOW_H
#define READERWINDOW_H

#include <QWidget>

class ApiClient;
class BookBrowsePage;
class MyBorrowPage;
class MyOverduePage;
class QLabel;

class ReaderWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ReaderWindow(ApiClient *apiClient, QWidget *parent = nullptr);
    void reloadData();

public slots:
    void refreshUser();

signals:
    void logoutRequested();
    void passwordChanged();

private:
    ApiClient *m_apiClient;
    QLabel *m_welcomeLabel;
    BookBrowsePage *m_bookBrowsePage;
    MyBorrowPage *m_myBorrowPage;
    MyOverduePage *m_myOverduePage;
};

#endif // READERWINDOW_H
