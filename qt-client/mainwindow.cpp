#include "mainwindow.h"

#include "adminwindow.h"
#include "apiclient.h"
#include "readerwindow.h"
#include "ui_mainwindow.h"

#include <QApplication>
#include <QMessageBox>
#include <QPushButton>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_apiClient(new ApiClient(this))
{
    ui->setupUi(this);

    connect(ui->loginButton, &QPushButton::clicked,
            this, &MainWindow::onLoginClicked);
    connect(m_apiClient, &ApiClient::loginSucceeded,
            this, &MainWindow::onLoginSucceeded);
    connect(m_apiClient, &ApiClient::loginFailed,
            this, &MainWindow::onLoginFailed);
    connect(m_apiClient, &ApiClient::sessionExpired,
            this, &MainWindow::onSessionExpired);
}

MainWindow::~MainWindow()
{
    delete m_readerWindow;
    delete m_adminWindow;
    delete ui;
}

void MainWindow::onLoginClicked()
{
    const QString username = ui->usernameEdit->text().trimmed();
    const QString password = ui->passwordEdit->text();

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, "提示", "请输入用户名和密码");
        return;
    }

    setLoginBusy(true);
    m_apiClient->login(username, password);
}

void MainWindow::onLoginSucceeded(const QJsonObject &user)
{
    setLoginBusy(false);
    ui->passwordEdit->clear();

    const QString role = user.value(QStringLiteral("role")).toString();

    if (role == QLatin1String("reader")) {
        const bool newlyCreated = !m_readerWindow;
        if (newlyCreated) {
            m_readerWindow = new ReaderWindow(m_apiClient);
            connect(m_readerWindow, &ReaderWindow::logoutRequested,
                    this, &MainWindow::onLogoutRequested);
            connect(m_readerWindow, &ReaderWindow::passwordChanged,
                    this, &MainWindow::onPasswordChanged);
        }
        if (m_adminWindow)
            m_adminWindow->hide();

        m_readerWindow->refreshUser();
        if (!newlyCreated)
            m_readerWindow->reloadData();
        m_readerWindow->show();
        m_readerWindow->raise();
        m_readerWindow->activateWindow();
        hide();
        return;
    }

    if (role == QLatin1String("admin")) {
        const bool newlyCreated = !m_adminWindow;
        if (newlyCreated) {
            m_adminWindow = new AdminWindow(m_apiClient);
            connect(m_adminWindow, &AdminWindow::logoutRequested,
                    this, &MainWindow::onLogoutRequested);
            connect(m_adminWindow, &AdminWindow::passwordChanged,
                    this, &MainWindow::onPasswordChanged);
        }
        if (m_readerWindow)
            m_readerWindow->hide();

        m_adminWindow->refreshUser();
        if (!newlyCreated)
            m_adminWindow->reloadData();
        m_adminWindow->show();
        m_adminWindow->raise();
        m_adminWindow->activateWindow();
        hide();
        return;
    }

    m_apiClient->clearSession();
    QMessageBox::warning(this, QStringLiteral("登录失败"),
                         QStringLiteral("无法识别用户角色，请检查账号配置。"));
    ui->passwordEdit->setFocus();
}

void MainWindow::onLoginFailed(const QString &message)
{
    setLoginBusy(false);
    ui->passwordEdit->clear();
    ui->passwordEdit->setFocus();

    QMessageBox::warning(this, QStringLiteral("登录失败"), message);
}

void MainWindow::onLogoutRequested()
{
    m_apiClient->clearSession();
    ui->usernameEdit->clear();
    ui->passwordEdit->clear();
    setLoginBusy(false);

    show();
    raise();
    activateWindow();
    ui->usernameEdit->setFocus();

    if (m_readerWindow)
        m_readerWindow->hide();
    if (m_adminWindow)
        m_adminWindow->hide();
}

void MainWindow::onSessionExpired()
{
    const QString username = ui->usernameEdit->text().trimmed();

    // A modal dialog (for example BookDetailDialog) may be open while its
    // request receives 401. Close it before bringing the login page back.
    if (QWidget *modal = QApplication::activeModalWidget()) {
        if (modal != this)
            modal->close();
    }

    onLogoutRequested();
    if (!username.isEmpty())
        ui->usernameEdit->setText(username);
    ui->passwordEdit->clear();
    ui->passwordEdit->setFocus();

    QMessageBox::warning(this, QStringLiteral("登录已过期"),
                         QStringLiteral("登录状态已失效，请重新登录。"));
}

void MainWindow::onPasswordChanged()
{
    const QString username = ui->usernameEdit->text().trimmed();
    onLogoutRequested();
    if (!username.isEmpty())
        ui->usernameEdit->setText(username);
    ui->passwordEdit->clear();
    ui->passwordEdit->setFocus();
}

void MainWindow::setLoginBusy(bool busy)
{
    ui->loginButton->setEnabled(!busy);
    ui->loginButton->setText(busy ? QStringLiteral("正在登录...")
                                  : QStringLiteral("登录"));
    ui->usernameEdit->setEnabled(!busy);
    ui->passwordEdit->setEnabled(!busy);
}
