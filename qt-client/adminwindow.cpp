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
#include <QStackedWidget>
#include <QTabBar>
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
    setWindowTitle(QStringLiteral("Booknest书巢 - 管理员端"));
    setMinimumSize(1080, 650);
    resize(1240, 760);

    auto *titleLabel = new QLabel(QStringLiteral("Booknest书巢"), this);
    titleLabel->setObjectName(QStringLiteral("brandTitle"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(22);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *roleLabel = new QLabel(QStringLiteral("管理员端"), this);
    roleLabel->setObjectName(QStringLiteral("roleBadge"));
    roleLabel->setAlignment(Qt::AlignCenter);
    roleLabel->setContentsMargins(10, 3, 10, 3);
    QFont roleFont = roleLabel->font();
    roleFont.setPointSize(9);
    roleFont.setBold(true);
    roleLabel->setFont(roleFont);

    auto *logoutButton = new QPushButton(QStringLiteral("退出登录"), this);
    logoutButton->setMinimumWidth(110);

    auto *profileButton = new QPushButton(QStringLiteral("个人中心"), this);
    profileButton->setObjectName(QStringLiteral("secondaryButton"));
    profileButton->setMinimumWidth(110);

    m_welcomeLabel->setObjectName(QStringLiteral("welcomeLabel"));
    m_welcomeLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QFont welcomeFont = m_welcomeLabel->font();
    welcomeFont.setPointSize(10);
    m_welcomeLabel->setFont(welcomeFont);

    auto *brandRow = new QHBoxLayout;
    brandRow->setSpacing(10);
    brandRow->setContentsMargins(0, 0, 0, 0);
    brandRow->addWidget(titleLabel);
    brandRow->addWidget(roleLabel, 0, Qt::AlignVCenter);
    brandRow->addStretch();

    auto *brandLayout = new QVBoxLayout;
    brandLayout->setSpacing(3);
    brandLayout->setContentsMargins(0, 0, 0, 0);
    brandLayout->addLayout(brandRow);
    brandLayout->addWidget(m_welcomeLabel);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(12);
    headerLayout->addLayout(brandLayout, 1);
    headerLayout->addWidget(profileButton);
    headerLayout->addWidget(logoutButton);

    m_bookManagePage = new BookManagePage(m_apiClient, this);
    m_categoryManagePage = new CategoryManagePage(m_apiClient, this);
    m_borrowManagePage = new BorrowManagePage(m_apiClient, this);
    m_readerManagePage = new ReaderManagePage(m_apiClient, this);
    m_overdueManagePage = new OverdueManagePage(m_apiClient, this);
    m_statisticsPage = new StatisticsPage(m_apiClient, this);

    auto *tabs = new QTabBar(this);
    tabs->setObjectName(QStringLiteral("navTabs"));
    tabs->setDocumentMode(true);
    tabs->setDrawBase(false);
    tabs->addTab(QStringLiteral("图书管理"));
    tabs->addTab(QStringLiteral("分类管理"));
    tabs->addTab(QStringLiteral("借阅管理"));
    tabs->addTab(QStringLiteral("读者管理"));
    tabs->addTab(QStringLiteral("逾期管理"));
    tabs->addTab(QStringLiteral("统计概览"));

    auto *stack = new QStackedWidget(this);
    stack->setObjectName(QStringLiteral("pageStack"));
    stack->addWidget(m_bookManagePage);
    stack->addWidget(m_categoryManagePage);
    stack->addWidget(m_borrowManagePage);
    stack->addWidget(m_readerManagePage);
    stack->addWidget(m_overdueManagePage);
    stack->addWidget(m_statisticsPage);

    auto *pageCard = new QFrame(this);
    pageCard->setObjectName(QStringLiteral("pageCard"));
    auto *cardLayout = new QVBoxLayout(pageCard);
    cardLayout->setContentsMargins(18, 18, 18, 18);
    cardLayout->setSpacing(0);
    cardLayout->addWidget(stack, 1);

    auto *hero = new QFrame(this);
    hero->setObjectName(QStringLiteral("navHero"));
    hero->setFixedHeight(230);

    auto *heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(40, 22, 40, 12);
    heroLayout->setSpacing(10);
    heroLayout->addLayout(headerLayout);
    heroLayout->addStretch();
    heroLayout->addWidget(tabs, 0, Qt::AlignLeft);

    auto *contentWrap = new QWidget(this);
    auto *contentLayout = new QVBoxLayout(contentWrap);
    contentLayout->setContentsMargins(40, 14, 40, 24);
    contentLayout->setSpacing(0);
    contentLayout->addWidget(pageCard, 1);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(hero);
    rootLayout->addWidget(contentWrap, 1);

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
    connect(tabs, &QTabBar::currentChanged,
            this, [this, stack](int index) {
        stack->setCurrentIndex(index);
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
