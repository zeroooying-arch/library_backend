#include "bookbrowsepage.h"
#include "apiclient.h"
#include "bookdetaildialog.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QtGlobal>
#include <QSignalBlocker>
#include "statustagdelegate.h"
#include "emptytablehelper.h"

BookBrowsePage::BookBrowsePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
{
    auto *titleLabel = new QLabel(QStringLiteral("图书浏览"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(
        QStringLiteral("搜索书名、作者、ISBN 或出版社"));

    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->addItem(QStringLiteral("全部分类"), 0);
    m_categoryCombo->setMinimumWidth(140);

    m_searchButton = new QPushButton(QStringLiteral("搜索"), this);
    m_resetButton = new QPushButton(QStringLiteral("重置"), this);

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(m_searchEdit, 1);
    filterLayout->addWidget(m_categoryCombo);
    filterLayout->addWidget(m_searchButton);
    filterLayout->addWidget(m_resetButton);

    m_bookTable = new QTableWidget(this);
    m_bookTable->setColumnCount(6);
    m_bookTable->setHorizontalHeaderLabels(QStringList{
        QStringLiteral("书名"),
        QStringLiteral("作者"),
        QStringLiteral("分类"),
        QStringLiteral("馆藏"),
        QStringLiteral("可借"),
        QStringLiteral("状态")
    });
    m_bookTable->setItemDelegateForColumn(5, new StatusTagDelegate(m_bookTable));
    new EmptyTableHelper(m_bookTable,
                         QStringLiteral("没有找到符合条件的图书"),
                         QStringLiteral("换个关键词或分类再试试"));
    m_bookTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_bookTable->verticalHeader()->setVisible(false);
    m_bookTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_bookTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_bookTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_bookTable->setAlternatingRowColors(true);
    m_bookTable->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        " }"));

    m_summaryLabel = new QLabel(QStringLiteral("共 0 本图书"), this);
    m_prevButton = new QPushButton(QStringLiteral("上一页"), this);
    m_nextButton = new QPushButton(QStringLiteral("下一页"), this);
    m_pageLabel = new QLabel(QStringLiteral("第 1 / 1 页"), this);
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
    rootLayout->addWidget(titleLabel);
    rootLayout->addLayout(filterLayout);
    rootLayout->addWidget(m_bookTable, 1);
    rootLayout->addLayout(pagerLayout);
    connect(m_searchButton, &QPushButton::clicked, this, [this]() {
        loadBooks(1);
    });

    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() {
        loadBooks(1);
    });

    connect(m_categoryCombo, &QComboBox::currentIndexChanged,
            this, [this](int) {
                loadBooks(1);
            });

    connect(m_resetButton, &QPushButton::clicked, this, [this]() {
        m_searchEdit->clear();

        {
            QSignalBlocker blocker(m_categoryCombo);
            m_categoryCombo->setCurrentIndex(0);
        }

        loadBooks(1);
    });

    connect(m_prevButton, &QPushButton::clicked, this, [this]() {
        if (m_currentPage > 1)
            loadBooks(m_currentPage - 1);
    });

    connect(m_nextButton, &QPushButton::clicked, this, [this]() {
        if (m_currentPage < m_totalPages)
            loadBooks(m_currentPage + 1);
    });

    connect(m_bookTable, &QTableWidget::cellClicked,
            this, [this](int row, int) {
        QTableWidgetItem *item = m_bookTable->item(row, 0);
        if (!item)
            return;

        const int bookId = item->data(Qt::UserRole).toInt();
        if (bookId <= 0)
            return;

        BookDetailDialog dialog(m_apiClient, bookId, this);
        connect(&dialog, &BookDetailDialog::bookBorrowed,
                this, [this]() {
            loadBooks(m_currentPage);
        });
        dialog.exec();
    });

    loadCategories();
}

void BookBrowsePage::refresh()
{
    loadCategories();
}

void BookBrowsePage::loadCategories()
{
    if (!m_apiClient)
        return;

    QNetworkReply *reply = m_apiClient->get(
        QStringLiteral("/api/categories"));

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        handleCategoriesReply(reply);
    });
}

void BookBrowsePage::handleCategoriesReply(QNetworkReply *reply)
{
    const int status = reply->attribute(
                                QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    if (status == 401)
        return;

    if (status == 0) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载分类失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorText));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject root =
        document.isObject() ? document.object() : QJsonObject();
    const QString serverMessage =
        root.value(QStringLiteral("message")).toString();

    if (status != 200) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载分类失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载分类失败"),
            QStringLiteral("服务器返回的数据格式不正确"));
        return;
    }

    if (root.value(QStringLiteral("code")).toInt(-1) != 200) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载分类失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("服务器返回错误")
                : serverMessage);
        return;
    }

    const QJsonArray categories =
        root.value(QStringLiteral("data")).toArray();

    {
        QSignalBlocker blocker(m_categoryCombo);

        m_categoryCombo->clear();
        m_categoryCombo->addItem(QStringLiteral("全部分类"), 0);

        for (const QJsonValue &value : categories) {
            const QJsonObject category = value.toObject();
            m_categoryCombo->addItem(
                category.value(QStringLiteral("category_name")).toString(),
                category.value(QStringLiteral("category_id")).toInt());
        }
    }

    loadBooks(1);
}

void BookBrowsePage::loadBooks(int page)
{
    if (!m_apiClient)
        return;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("page"),
                       QString::number(page));
    query.addQueryItem(QStringLiteral("page_size"),
                       QString::number(m_pageSize));

    const int categoryId = m_categoryCombo->currentData().toInt();
    if (categoryId > 0) {
        query.addQueryItem(QStringLiteral("category_id"),
                           QString::number(categoryId));
    }

    const QString keyword = m_searchEdit->text().trimmed();
    if (!keyword.isEmpty()) {
        query.addQueryItem(QStringLiteral("keyword"), keyword);
    }

    const QString path =
        QStringLiteral("/api/books?")
        + query.toString(QUrl::FullyEncoded);

    m_summaryLabel->setText(QStringLiteral("加载中..."));

    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        handleBooksReply(reply);
    });
}

void BookBrowsePage::handleBooksReply(QNetworkReply *reply)
{
    const int status = reply->attribute(
                                QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    if (status == 401)
        return;

    if (status == 0) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this,
            QStringLiteral("加载图书失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorText));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject root =
        document.isObject() ? document.object() : QJsonObject();
    const QString serverMessage =
        root.value(QStringLiteral("message")).toString();

    if (status != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this,
            QStringLiteral("加载图书失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this,
            QStringLiteral("加载图书失败"),
            QStringLiteral("服务器返回的数据格式不正确"));
        return;
    }

    if (root.value(QStringLiteral("code")).toInt(-1) != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        QMessageBox::warning(
            this,
            QStringLiteral("加载图书失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("服务器返回错误")
                : serverMessage);
        return;
    }

    const QJsonObject data =
        root.value(QStringLiteral("data")).toObject();

    m_currentPage = data.value(QStringLiteral("page")).toInt(1);
    m_pageSize = data.value(QStringLiteral("page_size")).toInt(10);
    m_total = data.value(QStringLiteral("total")).toInt();
    m_totalPages = data.value(QStringLiteral("total_pages")).toInt();
    if (m_totalPages <= 0 && m_total > 0)
        m_totalPages = (m_total + qMax(1, m_pageSize) - 1) / qMax(1, m_pageSize);

    fillBookTable(data.value(QStringLiteral("items")).toArray());

    m_summaryLabel->setText(
        QStringLiteral("共 %1 本图书").arg(m_total));
    m_pageLabel->setText(
        QStringLiteral("第 %1 / %2 页")
            .arg(m_currentPage)
            .arg(qMax(1, m_totalPages)));
    m_prevButton->setEnabled(m_currentPage > 1);
    m_nextButton->setEnabled(m_currentPage < m_totalPages);
}

void BookBrowsePage::fillBookTable(const QJsonArray &items)
{
    m_bookTable->setRowCount(items.size());

    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject book = items.at(row).toObject();

        const QString status = book.value(QStringLiteral("status")).toString();
        const QString statusText =
            status == QStringLiteral("active")
                ? QStringLiteral("在架")
                : QStringLiteral("已下架");

        const QStringList values{
            book.value(QStringLiteral("title")).toString(),
            book.value(QStringLiteral("author")).toString(),
            book.value(QStringLiteral("category_name")).toString(),
            QString::number(book.value(QStringLiteral("total_stock")).toInt()),
            QString::number(book.value(QStringLiteral("available_stock")).toInt()),
            statusText
        };

        for (int column = 0; column < values.size(); ++column) {
            auto *item = new QTableWidgetItem(values.at(column));
            item->setTextAlignment(Qt::AlignCenter);

            if (column == 0) {
                item->setData(Qt::UserRole,
                              book.value(QStringLiteral("book_id")).toInt());
            }

            m_bookTable->setItem(row, column, item);
        }
    }
}