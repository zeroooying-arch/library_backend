#include "statisticspage.h"
#include "apiclient.h"
#include "chartwidget.h"
#include "emptytablehelper.h"

#include <QAbstractItemView>
#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QVector>

namespace {

struct ApiReply
{
    int status = 0;
    bool ok = false;
    QJsonObject root;
    QString error;
};

ApiReply parseApiReply(QNetworkReply *reply)
{
    ApiReply result;
    result.status = reply->attribute(
                        QNetworkRequest::HttpStatusCodeAttribute)
                        .toInt();
    const QByteArray payload = reply->readAll();
    const QString networkError = reply->errorString();

    if (result.status == 0) {
        result.error =
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(networkError);
        return result;
    }

    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(payload, &parseError);
    const bool validObject = parseError.error == QJsonParseError::NoError
                             && document.isObject();
    result.root = validObject ? document.object() : QJsonObject();
    if (!validObject) {
        result.error =
            result.status != 200
                ? QStringLiteral("请求失败（HTTP %1）").arg(result.status)
                : QStringLiteral("服务器返回的数据格式不正确。");
        return result;
    }

    const QString serverMessage =
        result.root.value(QStringLiteral("message")).toString();
    if (result.status != 200
        || result.root.value(QStringLiteral("code")).toInt() != 200) {
        result.error = !serverMessage.isEmpty()
                           ? serverMessage
                           : (result.status != 200
                                  ? QStringLiteral("请求失败（HTTP %1）")
                                        .arg(result.status)
                                  : QStringLiteral(
                                        "服务器返回的数据格式不正确。"));
        return result;
    }

    result.ok = true;
    return result;
}

QTableWidgetItem *centeredItem(const QString &text)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignCenter);
    return item;
}

void configureTable(QTableWidget *table, const QStringList &headers)
{
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(30);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        "}"));
}

} // namespace

StatisticsPage::StatisticsPage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_periodCombo(new QComboBox(this))
    , m_refreshButton(new QPushButton(QStringLiteral("刷新"), this))
    , m_bookCountValue(nullptr)
    , m_totalStockValue(nullptr)
    , m_availableStockValue(nullptr)
    , m_currentBorrowsValue(nullptr)
    , m_readerCountValue(nullptr)
    , m_overdueCountValue(nullptr)
    , m_trendTable(new QTableWidget(this))
    , m_categoryTable(new QTableWidget(this))
    , m_popularTable(new QTableWidget(this))
    , m_trendChart(new VerticalBarChart(this))
    , m_categoryChart(new HorizontalBarChart(this))
    , m_popularChart(new HorizontalBarChart(this))
    , m_pendingRequests(0)
    , m_pendingError()
    , m_refreshing(false)
{
    auto *titleLabel = new QLabel(QStringLiteral("统计概览"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *hintLabel =
        new QLabel(QStringLiteral("馆藏、借阅与排行数据均由后端实时计算"), this);
    hintLabel->setStyleSheet(QStringLiteral("color: #555555;"));

    m_refreshButton->setMinimumWidth(90);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addSpacing(12);
    titleLayout->addWidget(hintLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_refreshButton);

    auto createCard = [this](const QString &caption, QLabel *&valueLabel) {
        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("statCard"));
        card->setStyleSheet(QStringLiteral(
            "QFrame#statCard {"
            " background-color: #F4F8FC;"
            " border: 1px solid #D6E4F0;"
            " border-radius: 6px;"
            "}"));
        card->setMinimumHeight(76);

        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(10, 8, 10, 8);
        layout->setSpacing(2);

        valueLabel = new QLabel(QStringLiteral("—"), card);
        QFont valueFont = valueLabel->font();
        valueFont.setPointSize(18);
        valueFont.setBold(true);
        valueLabel->setFont(valueFont);
        valueLabel->setAlignment(Qt::AlignCenter);

        auto *captionLabel = new QLabel(caption, card);
        captionLabel->setAlignment(Qt::AlignCenter);
        captionLabel->setStyleSheet(QStringLiteral("color: #555555;"));

        layout->addWidget(valueLabel);
        layout->addWidget(captionLabel);
        return card;
    };

    auto *cardsLayout = new QHBoxLayout;
    cardsLayout->setSpacing(10);
    cardsLayout->addWidget(createCard(QStringLiteral("图书种类总数"),
                                      m_bookCountValue));
    cardsLayout->addWidget(createCard(QStringLiteral("馆藏总册数"),
                                      m_totalStockValue));
    cardsLayout->addWidget(createCard(QStringLiteral("当前可借册数"),
                                      m_availableStockValue));
    cardsLayout->addWidget(createCard(QStringLiteral("当前借阅中"),
                                      m_currentBorrowsValue));
    cardsLayout->addWidget(createCard(QStringLiteral("读者总人数"),
                                      m_readerCountValue));
    cardsLayout->addWidget(createCard(QStringLiteral("当前逾期记录"),
                                      m_overdueCountValue));

    configureTable(m_trendTable,
                   {QStringLiteral("日期"), QStringLiteral("借阅数量"),
                    QStringLiteral("归还数量")});
    configureTable(m_categoryTable,
                   {QStringLiteral("分类"), QStringLiteral("图书种类"),
                    QStringLiteral("馆藏册数")});
    configureTable(m_popularTable,
                   {QStringLiteral("排名"), QStringLiteral("书名"),
                    QStringLiteral("作者"), QStringLiteral("分类"),
                    QStringLiteral("历史借阅次数")});
    new EmptyTableHelper(m_trendTable,
                         QStringLiteral("暂无借阅趋势数据"),
                         QStringLiteral("调整统计周期后重试"));
    new EmptyTableHelper(m_categoryTable,
                         QStringLiteral("暂无分类统计数据"),
                         QStringLiteral("馆藏中还没有可统计的图书"));
    new EmptyTableHelper(m_popularTable,
                         QStringLiteral("暂无热门图书数据"),
                         QStringLiteral("有借阅记录后会显示在这里"));

    m_periodCombo->addItem(QStringLiteral("按日"),
                           QStringLiteral("day"));
    m_periodCombo->addItem(QStringLiteral("按月"),
                           QStringLiteral("month"));
    m_periodCombo->setMinimumWidth(100);

    m_trendTable->setMinimumHeight(110);
    m_categoryTable->setMinimumHeight(100);
    m_popularTable->setMinimumHeight(130);
    m_trendChart->setObjectName(QStringLiteral("trendChart"));
    m_categoryChart->setObjectName(QStringLiteral("categoryChart"));
    m_popularChart->setObjectName(QStringLiteral("popularChart"));

    auto *trendBox = new QGroupBox(QStringLiteral("借阅趋势"), this);
    auto *trendLayout = new QVBoxLayout(trendBox);
    trendLayout->setSpacing(8);
    auto *periodLayout = new QHBoxLayout;
    periodLayout->addWidget(new QLabel(QStringLiteral("统计周期："),
                                       trendBox));
    periodLayout->addWidget(m_periodCombo);
    periodLayout->addStretch();
    trendLayout->addLayout(periodLayout);
    trendLayout->addWidget(m_trendChart);
    trendLayout->addWidget(m_trendTable, 1);

    auto *categoryBox = new QGroupBox(QStringLiteral("分类统计"), this);
    auto *categoryLayout = new QVBoxLayout(categoryBox);
    categoryLayout->setSpacing(8);
    categoryLayout->addWidget(m_categoryChart);
    categoryLayout->addWidget(m_categoryTable, 1);

    auto *popularBox =
        new QGroupBox(QStringLiteral("热门图书排行（前 10 名）"), this);
    auto *popularLayout = new QVBoxLayout(popularBox);
    popularLayout->setSpacing(8);
    popularLayout->addWidget(m_popularChart);
    popularLayout->addWidget(m_popularTable, 1);

    auto *leftColumn = new QVBoxLayout;
    leftColumn->setSpacing(12);
    leftColumn->addWidget(trendBox, 1);
    leftColumn->addWidget(categoryBox, 1);

    auto *columnsLayout = new QHBoxLayout;
    columnsLayout->setSpacing(12);
    columnsLayout->addLayout(leftColumn, 1);
    columnsLayout->addWidget(popularBox, 1);

    auto *content = new QWidget(this);
    content->setObjectName(QStringLiteral("statisticsContent"));
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(12);
    contentLayout->addLayout(titleLayout);
    contentLayout->addLayout(cardsLayout);
    contentLayout->addLayout(columnsLayout, 1);

    auto *scrollArea = new QScrollArea(this);
    scrollArea->setObjectName(QStringLiteral("statisticsScroll"));
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setWidget(content);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(scrollArea);

    connect(m_refreshButton, &QPushButton::clicked,
            this, &StatisticsPage::refresh);
    connect(m_periodCombo, &QComboBox::currentIndexChanged,
            this, [this](int) {
        refresh();
    });

    refresh();
}

void StatisticsPage::clearOverview()
{
    const QString placeholder = QStringLiteral("—");
    m_bookCountValue->setText(placeholder);
    m_totalStockValue->setText(placeholder);
    m_availableStockValue->setText(placeholder);
    m_currentBorrowsValue->setText(placeholder);
    m_readerCountValue->setText(placeholder);
    m_overdueCountValue->setText(placeholder);
}

void StatisticsPage::refresh()
{
    if (!m_apiClient || m_refreshing)
        return;

    m_refreshing = true;
    m_pendingRequests = 4;
    m_pendingError.clear();
    m_refreshButton->setEnabled(false);
    m_periodCombo->setEnabled(false);

    const QString period = m_periodCombo->currentData().toString().isEmpty()
                               ? QStringLiteral("day")
                               : m_periodCombo->currentData().toString();

    QNetworkReply *overviewReply =
        m_apiClient->get(QStringLiteral("/api/statistics/overview"));
    connect(overviewReply, &QNetworkReply::finished,
            this, [this, overviewReply]() {
        handleOverviewReply(overviewReply);
    });

    QNetworkReply *trendReply = m_apiClient->get(
        QStringLiteral("/api/statistics/borrow-trend?period=%1")
            .arg(period));
    connect(trendReply, &QNetworkReply::finished,
            this, [this, trendReply]() {
        handleTrendReply(trendReply);
    });

    QNetworkReply *categoryReply =
        m_apiClient->get(QStringLiteral("/api/statistics/category"));
    connect(categoryReply, &QNetworkReply::finished,
            this, [this, categoryReply]() {
        handleCategoryReply(categoryReply);
    });

    QNetworkReply *popularReply = m_apiClient->get(
        QStringLiteral("/api/statistics/popular-books?limit=10"));
    connect(popularReply, &QNetworkReply::finished,
            this, [this, popularReply]() {
        handlePopularReply(popularReply);
    });
}

void StatisticsPage::finishRequest()
{
    if (m_pendingRequests > 0)
        --m_pendingRequests;
    if (m_pendingRequests > 0)
        return;

    m_refreshing = false;
    m_refreshButton->setEnabled(true);
    m_periodCombo->setEnabled(true);

    if (!m_pendingError.isEmpty()) {
        const QString error = m_pendingError;
        m_pendingError.clear();
        QMessageBox::warning(this, QStringLiteral("加载失败"), error);
    }
}

void StatisticsPage::handleOverviewReply(QNetworkReply *reply)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();
    if (result.status == 401) {
        finishRequest();
        return;
    }
    if (!result.ok) {
        if (m_pendingError.isEmpty())
            m_pendingError = result.error;
        clearOverview();
        finishRequest();
        return;
    }

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    if (!dataValue.isObject()) {
        if (m_pendingError.isEmpty()) {
            m_pendingError =
                QStringLiteral("服务器返回的数据格式不正确。");
        }
        clearOverview();
        finishRequest();
        return;
    }

    const QJsonObject data = dataValue.toObject();
    m_bookCountValue->setText(
        QString::number(data.value(QStringLiteral("book_count"))
                            .toInt()));
    m_totalStockValue->setText(
        QString::number(data.value(QStringLiteral("total_stock"))
                            .toInt()));
    m_availableStockValue->setText(
        QString::number(data.value(QStringLiteral("available_stock"))
                            .toInt()));
    m_currentBorrowsValue->setText(
        QString::number(data.value(QStringLiteral("current_borrows"))
                            .toInt()));
    m_readerCountValue->setText(
        QString::number(data.value(QStringLiteral("reader_count"))
                            .toInt()));
    m_overdueCountValue->setText(
        QString::number(data.value(QStringLiteral("overdue_count"))
                            .toInt()));
    finishRequest();
}

void StatisticsPage::handleTrendReply(QNetworkReply *reply)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();
    if (result.status == 401) {
        finishRequest();
        return;
    }
    if (!result.ok) {
        if (m_pendingError.isEmpty())
            m_pendingError = result.error;
        m_trendTable->setRowCount(0);
        m_trendChart->clear();
        finishRequest();
        return;
    }

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    if (!dataValue.isArray()) {
        if (m_pendingError.isEmpty()) {
            m_pendingError =
                QStringLiteral("服务器返回的数据格式不正确。");
        }
        m_trendTable->setRowCount(0);
        m_trendChart->clear();
        finishRequest();
        return;
    }

    const QJsonArray items = dataValue.toArray();
    const bool isDaily =
        m_periodCombo->currentData().toString() != QLatin1String("month");
    QStringList labels;
    QVector<int> borrowCounts;
    QVector<int> returnCounts;
    labels.reserve(items.size());
    borrowCounts.reserve(items.size());
    returnCounts.reserve(items.size());
    m_trendTable->setRowCount(items.size());
    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject item = items.at(row).toObject();
        const QString date = item.value(QStringLiteral("date")).toString();
        const int borrowCount =
            item.value(QStringLiteral("borrow_count")).toInt();
        const int returnCount =
            item.value(QStringLiteral("return_count")).toInt();
        m_trendTable->setItem(row, 0, centeredItem(date));
        m_trendTable->setItem(
            row, 1, centeredItem(QString::number(borrowCount)));
        m_trendTable->setItem(
            row, 2, centeredItem(QString::number(returnCount)));
        labels.append(isDaily && date.size() >= 10 ? date.mid(5, 5) : date);
        borrowCounts.append(borrowCount);
        returnCounts.append(returnCount);
    }
    m_trendChart->setData(labels, borrowCounts, returnCounts);
    finishRequest();
}

void StatisticsPage::handleCategoryReply(QNetworkReply *reply)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();
    if (result.status == 401) {
        finishRequest();
        return;
    }
    if (!result.ok) {
        if (m_pendingError.isEmpty())
            m_pendingError = result.error;
        m_categoryTable->setRowCount(0);
        m_categoryChart->clear();
        finishRequest();
        return;
    }

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    if (!dataValue.isArray()) {
        if (m_pendingError.isEmpty()) {
            m_pendingError =
                QStringLiteral("服务器返回的数据格式不正确。");
        }
        m_categoryTable->setRowCount(0);
        m_categoryChart->clear();
        finishRequest();
        return;
    }

    const QJsonArray items = dataValue.toArray();
    QStringList labels;
    QVector<int> stockCounts;
    labels.reserve(items.size());
    stockCounts.reserve(items.size());
    m_categoryTable->setRowCount(items.size());
    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject item = items.at(row).toObject();
        QString categoryName =
            item.value(QStringLiteral("category_name")).toString();
        if (categoryName.isEmpty())
            categoryName = QStringLiteral("—");
        const int bookCount =
            item.value(QStringLiteral("book_count")).toInt();
        const int totalStock =
            item.value(QStringLiteral("total_stock")).toInt();
        m_categoryTable->setItem(row, 0,
                                 centeredItem(categoryName));
        m_categoryTable->setItem(
            row, 1, centeredItem(QString::number(bookCount)));
        m_categoryTable->setItem(
            row, 2, centeredItem(QString::number(totalStock)));
        labels.append(categoryName);
        stockCounts.append(totalStock);
    }
    m_categoryChart->setData(labels, stockCounts);
    finishRequest();
}

void StatisticsPage::handlePopularReply(QNetworkReply *reply)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();
    if (result.status == 401) {
        finishRequest();
        return;
    }
    if (!result.ok) {
        if (m_pendingError.isEmpty())
            m_pendingError = result.error;
        m_popularTable->setRowCount(0);
        m_popularChart->clear();
        finishRequest();
        return;
    }

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    if (!dataValue.isArray()) {
        if (m_pendingError.isEmpty()) {
            m_pendingError =
                QStringLiteral("服务器返回的数据格式不正确。");
        }
        m_popularTable->setRowCount(0);
        m_popularChart->clear();
        finishRequest();
        return;
    }

    const QJsonArray items = dataValue.toArray();
    QStringList labels;
    QVector<int> borrowCounts;
    labels.reserve(items.size());
    borrowCounts.reserve(items.size());
    m_popularTable->setRowCount(items.size());
    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject item = items.at(row).toObject();
        const QString title =
            item.value(QStringLiteral("title")).toString();
        QString categoryName =
            item.value(QStringLiteral("category_name")).toString();
        if (categoryName.isEmpty())
            categoryName = QStringLiteral("—");
        const int borrowCount =
            item.value(QStringLiteral("borrow_count")).toInt();
        m_popularTable->setItem(
            row, 0, centeredItem(QString::number(row + 1)));
        m_popularTable->setItem(row, 1, centeredItem(title));
        m_popularTable->setItem(
            row, 2,
            centeredItem(item.value(QStringLiteral("author")).toString()));
        m_popularTable->setItem(row, 3, centeredItem(categoryName));
        m_popularTable->setItem(
            row, 4, centeredItem(QString::number(borrowCount)));
        labels.append(QStringLiteral("%1. %2").arg(row + 1).arg(title));
        borrowCounts.append(borrowCount);
    }
    m_popularChart->setData(labels, borrowCounts);
    finishRequest();
}
