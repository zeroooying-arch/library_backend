#include "bookmanagepage.h"
#include "apiclient.h"
#include "bookeditdialog.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QUrlQuery>
#include <QVBoxLayout>
#include "statustagdelegate.h"
#include "emptytablehelper.h"

BookManagePage::BookManagePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_keywordEdit(new QLineEdit(this))
    , m_categoryCombo(new QComboBox(this))
    , m_statusCombo(new QComboBox(this))
    , m_searchButton(new QPushButton(QStringLiteral("搜索"), this))
    , m_resetButton(new QPushButton(QStringLiteral("重置"), this))
    , m_addButton(new QPushButton(QStringLiteral("新增图书"), this))
    , m_bookTable(new QTableWidget(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 本图书"), this))
    , m_prevButton(new QPushButton(QStringLiteral("上一页"), this))
    , m_nextButton(new QPushButton(QStringLiteral("下一页"), this))
    , m_pageLabel(new QLabel(QStringLiteral("第 1 / 1 页"), this))
{
    auto *titleLabel = new QLabel(QStringLiteral("图书管理"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    m_addButton->setMinimumWidth(110);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_addButton);

    m_keywordEdit->setPlaceholderText(
        QStringLiteral("搜索书名、作者、ISBN 或出版社"));

    m_categoryCombo->addItem(QStringLiteral("全部分类"), 0);
    m_categoryCombo->setMinimumWidth(140);

    m_statusCombo->addItem(QStringLiteral("全部状态"), QString());
    m_statusCombo->addItem(QStringLiteral("上架"), QStringLiteral("active"));
    m_statusCombo->addItem(QStringLiteral("已下架"),
                           QStringLiteral("off_shelf"));
    m_statusCombo->setMinimumWidth(120);

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(m_keywordEdit, 1);
    filterLayout->addWidget(m_categoryCombo);
    filterLayout->addWidget(m_statusCombo);
    filterLayout->addWidget(m_searchButton);
    filterLayout->addWidget(m_resetButton);

    m_bookTable->setColumnCount(8);
    m_bookTable->setHorizontalHeaderLabels({
        QStringLiteral("书名"),
        QStringLiteral("作者"),
        QStringLiteral("分类"),
        QStringLiteral("ISBN"),
        QStringLiteral("馆藏"),
        QStringLiteral("可借"),
        QStringLiteral("状态"),
        QStringLiteral("操作"),
    });
    m_bookTable->setItemDelegateForColumn(6, new StatusTagDelegate(m_bookTable));
    new EmptyTableHelper(m_bookTable,
                         QStringLiteral("没有找到符合条件的图书"),
                         QStringLiteral("调整关键词、分类或状态筛选"));
    m_bookTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_bookTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_bookTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_bookTable->setAlternatingRowColors(true);
    m_bookTable->verticalHeader()->setVisible(false);
    m_bookTable->verticalHeader()->setDefaultSectionSize(42);
    m_bookTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_bookTable->horizontalHeader()->setSectionResizeMode(
        7, QHeaderView::Fixed);
    m_bookTable->setColumnWidth(7, 170);
    m_bookTable->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        "}"));

    m_prevButton->setEnabled(false);
    m_nextButton->setEnabled(false);

    auto *pagerLayout = new QHBoxLayout;
    pagerLayout->addWidget(m_summaryLabel);
    pagerLayout->addStretch();
    pagerLayout->addWidget(m_prevButton);
    pagerLayout->addWidget(m_pageLabel);
    pagerLayout->addWidget(m_nextButton);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(12);
    rootLayout->addLayout(titleLayout);
    rootLayout->addLayout(filterLayout);
    rootLayout->addWidget(m_bookTable, 1);
    rootLayout->addLayout(pagerLayout);

    connect(m_searchButton, &QPushButton::clicked,
            this, [this]() {
        loadBooks(1);
    });
    connect(m_keywordEdit, &QLineEdit::returnPressed,
            this, [this]() {
        loadBooks(1);
    });
    connect(m_categoryCombo, &QComboBox::currentIndexChanged,
            this, [this](int) {
        loadBooks(1);
    });
    connect(m_statusCombo, &QComboBox::currentIndexChanged,
            this, [this](int) {
        loadBooks(1);
    });
    connect(m_resetButton, &QPushButton::clicked,
            this, [this]() {
        {
            const QSignalBlocker keywordBlocker(m_keywordEdit);
            const QSignalBlocker categoryBlocker(m_categoryCombo);
            const QSignalBlocker statusBlocker(m_statusCombo);
            m_keywordEdit->clear();
            m_categoryCombo->setCurrentIndex(0);
            m_statusCombo->setCurrentIndex(0);
        }
        loadBooks(1);
    });
    connect(m_prevButton, &QPushButton::clicked,
            this, [this]() {
        if (m_currentPage > 1)
            loadBooks(m_currentPage - 1);
    });
    connect(m_nextButton, &QPushButton::clicked,
            this, [this]() {
        if (m_currentPage < m_totalPages)
            loadBooks(m_currentPage + 1);
    });
    connect(m_addButton, &QPushButton::clicked,
            this, &BookManagePage::openAddDialog);

    refresh();
}

void BookManagePage::refresh()
{
    loadCategories();
    loadBooks(1);
}

void BookManagePage::loadCategories()
{
    if (!m_apiClient)
        return;

    QNetworkReply *reply = m_apiClient->get(
        QStringLiteral("/api/categories"));
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleCategoriesReply(reply);
    });
}

void BookManagePage::handleCategoriesReply(QNetworkReply *reply)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(
                           QNetworkRequest::HttpStatusCodeAttribute)
                           .toInt();
    reply->deleteLater();

    if (status != 200)
        return;

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (!document.isObject())
        return;

    const QJsonObject response = document.object();
    if (response.value(QStringLiteral("code")).toInt() != 200)
        return;

    const QJsonValue dataValue = response.value(QStringLiteral("data"));
    if (!dataValue.isArray())
        return;

    m_categories = dataValue.toArray();

    const int selectedCategory = m_categoryCombo->currentData().toInt();
    const QSignalBlocker blocker(m_categoryCombo);
    m_categoryCombo->clear();
    m_categoryCombo->addItem(QStringLiteral("全部分类"), 0);

    for (const QJsonValue &value : m_categories) {
        const QJsonObject category = value.toObject();
        m_categoryCombo->addItem(
            category.value(QStringLiteral("category_name")).toString(),
            category.value(QStringLiteral("category_id")).toInt());
    }

    const int index = m_categoryCombo->findData(selectedCategory);
    m_categoryCombo->setCurrentIndex(index >= 0 ? index : 0);
}

void BookManagePage::loadBooks(int page)
{
    if (!m_apiClient)
        return;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("page"), QString::number(page));
    query.addQueryItem(QStringLiteral("page_size"),
                       QString::number(m_pageSize));

    const QString keyword = m_keywordEdit->text().trimmed();
    if (!keyword.isEmpty())
        query.addQueryItem(QStringLiteral("keyword"), keyword);

    const int categoryId = m_categoryCombo->currentData().toInt();
    if (categoryId > 0)
        query.addQueryItem(QStringLiteral("category_id"),
                           QString::number(categoryId));

    const QString status = m_statusCombo->currentData().toString();
    if (!status.isEmpty())
        query.addQueryItem(QStringLiteral("status"), status);

    const QString path = QStringLiteral("/api/books?%1")
                             .arg(query.toString(QUrl::FullyEncoded));

    m_summaryLabel->setText(QStringLiteral("加载中..."));

    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleBooksReply(reply);
    });
}

void BookManagePage::handleBooksReply(QNetworkReply *reply)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(
                           QNetworkRequest::HttpStatusCodeAttribute)
                           .toInt();
    const QString errorString = reply->errorString();
    reply->deleteLater();

    if (status == 401)
        return;

    if (status == 0) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this, QStringLiteral("加载图书失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorString));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response = document.isObject()
                                     ? document.object()
                                     : QJsonObject();
    const QString serverMessage = response.value(
                                      QStringLiteral("message")).toString();

    if (status != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this, QStringLiteral("加载图书失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this, QStringLiteral("加载图书失败"),
            QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    if (response.value(QStringLiteral("code")).toInt() != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this, QStringLiteral("加载图书失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("加载图书失败。")
                : serverMessage);
        return;
    }

    const QJsonObject data = response.value(QStringLiteral("data")).toObject();
    m_currentPage = qMax(1, data.value(QStringLiteral("page")).toInt(1));
    m_pageSize = qMax(1, data.value(QStringLiteral("page_size")).toInt(10));
    m_total = qMax(0, data.value(QStringLiteral("total")).toInt());

    int totalPages = data.value(QStringLiteral("total_pages")).toInt();
    if (totalPages <= 0 && m_total > 0)
        totalPages = (m_total + m_pageSize - 1) / m_pageSize;
    m_totalPages = qMax(0, totalPages);

    if (m_totalPages > 0 && m_currentPage > m_totalPages) {
        loadBooks(m_totalPages);
        return;
    }

    fillTable(data.value(QStringLiteral("items")).toArray());

    m_summaryLabel->setText(
        QStringLiteral("共 %1 本图书").arg(m_total));
    m_pageLabel->setText(
        QStringLiteral("第 %1 / %2 页")
            .arg(m_currentPage)
            .arg(qMax(1, m_totalPages)));
    m_prevButton->setEnabled(m_currentPage > 1);
    m_nextButton->setEnabled(m_totalPages > 0
                             && m_currentPage < m_totalPages);
}

void BookManagePage::fillTable(const QJsonArray &items)
{
    m_bookTable->setRowCount(0);
    m_bookTable->setRowCount(items.size());

    auto makeItem = [](const QString &text) {
        auto *item = new QTableWidgetItem(text);
        item->setTextAlignment(Qt::AlignCenter);
        return item;
    };

    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject book = items.at(row).toObject();
        const int bookId = book.value(QStringLiteral("book_id")).toInt();
        const QString title = book.value(QStringLiteral("title")).toString();
        const QString bookStatus = book.value(
                                       QStringLiteral("status")).toString();

        QTableWidgetItem *titleItem = makeItem(title);
        titleItem->setData(Qt::UserRole, bookId);
        m_bookTable->setItem(row, 0, titleItem);

        m_bookTable->setItem(
            row, 1, makeItem(book.value(QStringLiteral("author")).toString()));
        m_bookTable->setItem(
            row, 2, makeItem(book.value(
                       QStringLiteral("category_name")).toString()));

        const QString isbn = book.value(QStringLiteral("isbn")).toString();
        m_bookTable->setItem(
            row, 3, makeItem(isbn.isEmpty() ? QStringLiteral("—") : isbn));
        m_bookTable->setItem(
            row, 4, makeItem(QString::number(
                       book.value(QStringLiteral("total_stock")).toInt())));
        m_bookTable->setItem(
            row, 5, makeItem(QString::number(
                       book.value(QStringLiteral("available_stock")).toInt())));

        const bool isActive = bookStatus == QLatin1String("active");
        m_bookTable->setItem(
            row, 6, makeItem(isActive ? QStringLiteral("上架")
                                      : QStringLiteral("已下架")));

        auto *opsWidget = new QWidget(this);
        auto *opsLayout = new QHBoxLayout(opsWidget);
        opsLayout->setContentsMargins(4, 0, 4, 0);
        opsLayout->setSpacing(4);

        auto *editButton = new QPushButton(QStringLiteral("编辑"), opsWidget);
        auto *toggleButton = new QPushButton(
            isActive ? QStringLiteral("下架") : QStringLiteral("上架"),
            opsWidget);
        editButton->setMinimumWidth(60);
        toggleButton->setMinimumWidth(60);

        opsLayout->addStretch();
        opsLayout->addWidget(editButton);
        opsLayout->addWidget(toggleButton);
        opsLayout->addStretch();

        connect(editButton, &QPushButton::clicked,
                this, [this, bookId]() {
            editBook(bookId);
        });

        QPointer<QPushButton> togglePtr(toggleButton);
        connect(toggleButton, &QPushButton::clicked,
                this, [this, bookId, title, bookStatus, togglePtr]() {
            toggleBookStatus(bookId, title, bookStatus, togglePtr);
        });

        m_bookTable->setCellWidget(row, 7, opsWidget);
    }
}

void BookManagePage::openAddDialog()
{
    if (m_categories.isEmpty()) {
        QMessageBox::warning(
            this, QStringLiteral("无法新增图书"),
            QStringLiteral("分类列表尚未加载，请稍后重试。"));
        return;
    }

    BookEditDialog dialog(m_apiClient, m_categories, QJsonObject(), this);
    if (dialog.exec() == QDialog::Accepted)
        loadBooks(1);
}

void BookManagePage::editBook(int bookId)
{
    if (!m_apiClient)
        return;

    if (m_categories.isEmpty()) {
        QMessageBox::warning(
            this, QStringLiteral("无法编辑图书"),
            QStringLiteral("分类列表尚未加载，请稍后重试。"));
        return;
    }

    const QString path = QStringLiteral("/api/books/%1").arg(bookId);
    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleBookDetailReply(reply);
    });
}

void BookManagePage::handleBookDetailReply(QNetworkReply *reply)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(
                           QNetworkRequest::HttpStatusCodeAttribute)
                           .toInt();
    const QString errorString = reply->errorString();
    reply->deleteLater();

    if (status == 401)
        return;

    if (status == 0) {
        QMessageBox::warning(
            this, QStringLiteral("加载图书详情失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorString));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response = document.isObject()
                                     ? document.object()
                                     : QJsonObject();
    const QString serverMessage = response.value(
                                      QStringLiteral("message")).toString();

    if (status != 200
        || parseError.error != QJsonParseError::NoError
        || !document.isObject()
        || response.value(QStringLiteral("code")).toInt() != 200) {
        QMessageBox::warning(
            this, QStringLiteral("加载图书详情失败"),
            serverMessage.isEmpty()
                ? (status != 200
                       ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                       : QStringLiteral("服务器返回的数据格式不正确。"))
                : serverMessage);
        return;
    }

    const QJsonObject book = response.value(QStringLiteral("data")).toObject();
    BookEditDialog dialog(m_apiClient, m_categories, book, this);
    if (dialog.exec() == QDialog::Accepted)
        loadBooks(m_currentPage);
}

void BookManagePage::toggleBookStatus(int bookId, const QString &title,
                                      const QString &currentStatus,
                                      QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;

    const bool goingOffShelf = currentStatus == QLatin1String("active");
    if (goingOffShelf) {
        QMessageBox confirm(QMessageBox::Question, QStringLiteral("确认下架"),
                            QStringLiteral("确定要下架《%1》吗？\n"
                                           "下架后读者将无法借阅该书，"
                                           "历史借阅记录仍会保留。")
                                .arg(title),
                            QMessageBox::NoButton, this);
        confirm.setTextFormat(Qt::PlainText);
        QPushButton *confirmButton = confirm.addButton(
            QStringLiteral("下架"), QMessageBox::DestructiveRole);
        confirm.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
        confirm.setDefaultButton(confirmButton);
        confirm.exec();
        if (confirm.clickedButton() != confirmButton)
            return;
    }

    const QString newStatus = goingOffShelf
                                  ? QStringLiteral("off_shelf")
                                  : QStringLiteral("active");
    if (button) {
        button->setEnabled(false);
        button->setText(QStringLiteral("处理中..."));
    }

    QJsonObject body;
    body.insert(QStringLiteral("status"), newStatus);

    const QString path = QStringLiteral("/api/books/%1").arg(bookId);
    QNetworkReply *reply = m_apiClient->put(path, body);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, title, newStatus, button]() {
        handleStatusReply(reply, title, newStatus, button);
    });
}

void BookManagePage::handleStatusReply(QNetworkReply *reply,
                                       const QString &title,
                                       const QString &newStatus,
                                       QPointer<QPushButton> button)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(
                           QNetworkRequest::HttpStatusCodeAttribute)
                           .toInt();
    const QString errorString = reply->errorString();
    reply->deleteLater();

    auto restoreButton = [button, newStatus]() {
        if (button) {
            button->setEnabled(true);
            button->setText(newStatus == QLatin1String("off_shelf")
                                ? QStringLiteral("下架")
                                : QStringLiteral("上架"));
        }
    };

    if (status == 401) {
        restoreButton();
        return;
    }

    if (status == 0) {
        restoreButton();
        QMessageBox::warning(
            this, QStringLiteral("修改图书状态失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorString));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response = document.isObject()
                                     ? document.object()
                                     : QJsonObject();
    const QString serverMessage = response.value(
                                      QStringLiteral("message")).toString();

    if (status != 200
        || parseError.error != QJsonParseError::NoError
        || !document.isObject()
        || response.value(QStringLiteral("code")).toInt() != 200) {
        restoreButton();
        QMessageBox::warning(
            this, QStringLiteral("修改图书状态失败"),
            serverMessage.isEmpty()
                ? (status != 200
                       ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                       : QStringLiteral("服务器返回的数据格式不正确。"))
                : serverMessage);
        return;
    }

    restoreButton();
    const bool nowOffShelf = newStatus == QLatin1String("off_shelf");
    QMessageBox::information(
        this,
        nowOffShelf ? QStringLiteral("下架成功") : QStringLiteral("上架成功"),
        QStringLiteral("《%1》已%2。")
            .arg(title, nowOffShelf ? QStringLiteral("下架")
                                    : QStringLiteral("上架")));

    loadBooks(m_currentPage);
}
