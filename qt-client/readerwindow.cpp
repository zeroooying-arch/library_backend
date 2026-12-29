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
#include <QStackedWidget>
#include <QTabBar>
#include <QVBoxLayout>

ReaderWindow::ReaderWindow(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_welcomeLabel(new QLabel(this))
    , m_bookBrowsePage(nullptr)
    , m_myBorrowPage(nullptr)
    , m_myOverduePage(nullptr)
{
    setWindowTitle(QStringLiteral("Booknest书巢 - 读者端"));
    setMinimumSize(900, 560);
    resize(1040, 680);

    auto *titleLabel = new QLabel(QStringLiteral("Booknest书巢"), this);
    titleLabel->setObjectName(QStringLiteral("brandTitle"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(22);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *roleLabel = new QLabel(QStringLiteral("读者端"), this);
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

    m_bookBrowsePage = new BookBrowsePage(m_apiClient, this);
    m_myBorrowPage = new MyBorrowPage(m_apiClient, this);
    m_myOverduePage = new MyOverduePage(m_apiClient, this);

    auto *tabs = new QTabBar(this);
    tabs->setObjectName(QStringLiteral("navTabs"));
    tabs->setDocumentMode(true);
    tabs->setDrawBase(false);
    tabs->addTab(QStringLiteral("图书浏览"));
    tabs->addTab(QStringLiteral("我的借阅"));
    tabs->addTab(QStringLiteral("我的逾期"));

    auto *stack = new QStackedWidget(this);
    stack->setObjectName(QStringLiteral("pageStack"));
    stack->addWidget(m_bookBrowsePage);
    stack->addWidget(m_myBorrowPage);
    stack->addWidget(m_myOverduePage);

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
            this, &ReaderWindow::logoutRequested);
    connect(profileButton, &QPushButton::clicked, this, [this]() {
        ProfileDialog dialog(m_apiClient, this);
        if (dialog.exec() == QDialog::Accepted && dialog.passwordChanged())
            emit passwordChanged();
    });
    connect(tabs, &QTabBar::currentChanged,
            this, [this, stack](int index) {
                stack->setCurrentIndex(index);
                if (stack->widget(index) == m_myBorrowPage)
                    m_myBorrowPage->refresh();
                else if (stack->widget(index) == m_myOverduePage)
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