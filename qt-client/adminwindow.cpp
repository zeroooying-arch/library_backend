#include "adminwindow.h"
#include "apiclient.h"
#include "bookmanagepage.h"
#include "borrowmanagepage.h"
#include "categorymanagepage.h"
#include "overduemanagepage.h"
#include "profiledialog.h"
#include "readermanagepage.h"
#include "statisticspage.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

AdminWindow::AdminWindow(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_welcomeLabel(new QLabel(this))
    , m_bookManagePage(nullptr)
    , m_categoryManagePage(nullptr)
    , m_borrowManagePage(nullptr)
    , m_readerManagePage(nullptr)
    , m_overdueManagePage(nullptr)
    , m_statisticsPage(nullptr)
{
    setWindowTitle(QStringLiteral("图书馆管理系统 - 管理员端"));
    setMinimumSize(1080, 650);
    resize(1240, 760);

    auto *titleLabel = new QLabel(QStringLiteral("管理员端"), this);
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

    m_bookManagePage = new BookManagePage(m_apiClient, this);
    m_categoryManagePage = new CategoryManagePage(m_apiClient, this);
    m_borrowManagePage = new BorrowManagePage(m_apiClient, this);
    m_readerManagePage = new ReaderManagePage(m_apiClient, this);
    m_overdueManagePage = new OverdueManagePage(m_apiClient, this);
    m_statisticsPage = new StatisticsPage(m_apiClient, this);

    auto *tabs = new QTabWidget(this);
    tabs->setDocumentMode(true);
    tabs->addTab(m_bookManagePage, QStringLiteral("图书管理"));
    tabs->addTab(m_categoryManagePage, QStringLiteral("分类管理"));
    tabs->addTab(m_borrowManagePage, QStringLiteral("借阅管理"));
    tabs->addTab(m_readerManagePage, QStringLiteral("读者管理"));
    tabs->addTab(m_overdueManagePage, QStringLiteral("逾期管理"));
    tabs->addTab(m_statisticsPage, QStringLiteral("统计概览"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(36, 28, 36, 28);
    rootLayout->setSpacing(18);
    rootLayout->addLayout(headerLayout);
    rootLayout->addWidget(line);
    rootLayout->addWidget(m_welcomeLabel);
    rootLayout->addWidget(tabs, 1);

    connect(logoutButton, &QPushButton::clicked,
            this, &AdminWindow::logoutRequested);
    connect(profileButton, &QPushButton::clicked, this, [this]() {
        ProfileDialog dialog(m_apiClient, this);
        if (dialog.exec() == QDialog::Accepted && dialog.passwordChanged())
            emit passwordChanged();
    });
    connect(m_categoryManagePage, &CategoryManagePage::categoriesChanged,
            m_bookManagePage, &BookManagePage::refresh);
    connect(m_borrowManagePage, &BorrowManagePage::bookReturned,
            m_bookManagePage, &BookManagePage::refresh);
    connect(m_borrowManagePage, &BorrowManagePage::bookReturned,
            m_overdueManagePage, &OverdueManagePage::refresh);
    connect(m_overdueManagePage, &OverdueManagePage::bookReturned,
            m_bookManagePage, &BookManagePage::refresh);
    connect(m_overdueManagePage, &OverdueManagePage::bookReturned,
            m_borrowManagePage, &BorrowManagePage::refresh);
    connect(tabs, &QTabWidget::currentChanged,
            this, [this](int index) {
        if (index == 0)
            m_bookManagePage->refresh();
        else if (index == 1)
            m_categoryManagePage->refresh();
        else if (index == 2)
            m_borrowManagePage->refresh();
        else if (index == 3)
            m_readerManagePage->refresh();
        else if (index == 4)
            m_overdueManagePage->refresh();
        else if (index == 5)
            m_statisticsPage->refresh();
    });

    refreshUser();
}

void AdminWindow::reloadData()
{
    m_bookManagePage->refresh();
    m_categoryManagePage->refresh();
    m_borrowManagePage->refresh();
    m_readerManagePage->refresh();
    m_overdueManagePage->refresh();
    m_statisticsPage->refresh();
}

void AdminWindow::refreshUser()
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
        displayName = QStringLiteral("管理员");

    m_welcomeLabel->setText(QStringLiteral("欢迎，%1！").arg(displayName));
}
