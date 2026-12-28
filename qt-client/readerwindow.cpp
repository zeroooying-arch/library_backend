#include "readerwindow.h"
#include "apiclient.h"
#include "bookbrowsepage.h"
#include "myborrowpage.h"
#include "myoverduepage.h"
#include "profiledialog.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

ReaderWindow::ReaderWindow(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_welcomeLabel(new QLabel(this))
    , m_bookBrowsePage(nullptr)
    , m_myBorrowPage(nullptr)
    , m_myOverduePage(nullptr)
{
    setWindowTitle(QStringLiteral("图书馆管理系统 - 读者端"));
    setMinimumSize(900, 560);
    resize(1040, 680);

    auto *titleLabel = new QLabel(QStringLiteral("读者端"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(22);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *logoutButton = new QPushButton(QStringLiteral("退出登录"), this);
    logoutButton->setMinimumWidth(120);
    auto *profileButton = new QPushButton(QStringLiteral("个人中心"), this);
    profileButton->setMinimumWidth(120);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(profileButton);
    headerLayout->addWidget(logoutButton);

    auto *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);

    m_welcomeLabel->setObjectName(QStringLiteral("welcomeLabel"));
    m_welcomeLabel->setAlignment(Qt::AlignCenter);
    QFont welcomeFont = m_welcomeLabel->font();
    welcomeFont.setPointSize(15);
    m_welcomeLabel->setFont(welcomeFont);

    m_bookBrowsePage = new BookBrowsePage(m_apiClient, this);
    m_myBorrowPage = new MyBorrowPage(m_apiClient, this);
    m_myOverduePage = new MyOverduePage(m_apiClient, this);

    auto *tabs = new QTabWidget(this);
    tabs->setDocumentMode(true);
    tabs->addTab(m_bookBrowsePage, QStringLiteral("图书浏览"));
    tabs->addTab(m_myBorrowPage, QStringLiteral("我的借阅"));
    tabs->addTab(m_myOverduePage, QStringLiteral("我的逾期"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(36, 28, 36, 28);
    rootLayout->setSpacing(18);
    rootLayout->addLayout(headerLayout);
    rootLayout->addWidget(line);
    rootLayout->addWidget(m_welcomeLabel);
    rootLayout->addWidget(tabs, 1);

    connect(logoutButton, &QPushButton::clicked,
            this, &ReaderWindow::logoutRequested);
    connect(profileButton, &QPushButton::clicked, this, [this]() {
        ProfileDialog dialog(m_apiClient, this);
        if (dialog.exec() == QDialog::Accepted && dialog.passwordChanged())
            emit passwordChanged();
    });
    connect(tabs, &QTabWidget::currentChanged,
            this, [this, tabs](int index) {
        if (tabs->widget(index) == m_myBorrowPage)
            m_myBorrowPage->refresh();
        else if (tabs->widget(index) == m_myOverduePage)
            m_myOverduePage->refresh();
    });

    refreshUser();
}

void ReaderWindow::reloadData()
{
    if (m_bookBrowsePage)
        m_bookBrowsePage->refresh();
    if (m_myBorrowPage)
        m_myBorrowPage->refresh();
    if (m_myOverduePage)
        m_myOverduePage->refresh();
}

void ReaderWindow::refreshUser()
{
    if (!m_apiClient) {
        m_welcomeLabel->setText(QStringLiteral("欢迎！"));
        return;
    }

    const QJsonObject user = m_apiClient->currentUser();
    QString displayName = user.value(QStringLiteral("real_name")).toString();
    if (displayName.isEmpty())
        displayName = user.value(QStringLiteral("username")).toString();
    if (displayName.isEmpty())
        displayName = QStringLiteral("读者");

    m_welcomeLabel->setText(QStringLiteral("欢迎，%1！").arg(displayName));
}
