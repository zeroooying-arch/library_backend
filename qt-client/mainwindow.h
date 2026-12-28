#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QJsonObject>
#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class ApiClient;
class AdminWindow;
class ReaderWindow;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onLoginClicked();
    void onLoginSucceeded(const QJsonObject &user);
    void onLoginFailed(const QString &message);
    void onLogoutRequested();
    void onSessionExpired();
    void onPasswordChanged();

private:
    void setLoginBusy(bool busy);

    Ui::MainWindow *ui;
    ApiClient *m_apiClient;
    ReaderWindow *m_readerWindow = nullptr;
    AdminWindow *m_adminWindow = nullptr;
};
#endif // MAINWINDOW_H
