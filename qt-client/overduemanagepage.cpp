#include "overduemanagepage.h"
#include "apiclient.h"
#include "emptytablehelper.h"

#include <QAbstractItemView>
#include <QColor>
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
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

namespace {

void showPlainMessage(QWidget *parent, QMessageBox::Icon icon,
                      const QString &title, const QString &text)
{
    QMessageBox box(icon, title, text, QMessageBox::Ok, parent);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

} // namespace

OverdueManagePage::OverdueManagePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_keywordEdit(new QLineEdit(this))
    , m_searchButton(new QPushButton(QStringLiteral("搜索"), this))
    , m_resetButton(new QPushButton(QStringLiteral("重置"), this))
    , m_refreshButton(new QPushButton(QStringLiteral("刷新"), this))
    , m_recordTable(new QTableWidget(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 条逾期记录"), this))
    , m_prevButton(new QPushButton(QStringLiteral("上一页"), this))
    , m_nextButton(new QPushButton(QStringLiteral("下一页"), this))
    , m_pageLabel(new QLabel(QStringLiteral("第 1 / 1 页"), this))
{
    auto *titleLabel = new QLabel(QStringLiteral("逾期管理"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *hintLabel = new QLabel(
        QStringLiteral("以下为已超过应还日期且尚未归还的借阅记录。"), this);
    hintLabel->setStyleSheet(QStringLiteral("color: #555555;"));

    m_refreshButton->setMinimumWidth(90);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addSpacing(16);
    titleLayout->addWidget(hintLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_refreshButton);

    m_keywordEdit->setPlaceholderText(
        QStringLiteral("搜索读者姓名/账号、书名"));

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(m_keywordEdit, 1);
    filterLayout->addWidget(m_searchButton);
    filterLayout->addWidget(m_resetButton);

    m_recordTable->setColumnCount(7);
    m_recordTable->setHorizontalHeaderLabels({
        QStringLiteral("借阅编号"),
        QStringLiteral("读者"),
        QStringLiteral("书名"),
        QStringLiteral("借阅日期"),
        QStringLiteral("应还日期"),
        QStringLiteral("逾期天数"),
        QStringLiteral("操作"),
    });
    m_recordTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recordTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recordTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_recordTable->setAlternatingRowColors(true);
    m_recordTable->verticalHeader()->setVisible(false);
    m_recordTable->verticalHeader()->setDefaultSectionSize(42);
    m_recordTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);
    m_recordTable->horizontalHeader()->setSectionResizeMode(
        6, QHeaderView::Fixed);
    m_recordTable->setColumnWidth(6, 110);
    m_recordTable->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        "}"));
    new EmptyTableHelper(m_recordTable,
                         QStringLiteral("暂无逾期记录"),
                         QStringLiteral("当前没有需要处理的逾期图书"));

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
    rootLayout->addWidget(m_recordTable, 1);
    rootLayout->addLayout(pagerLayout);

    connect(m_searchButton, &QPushButton::clicked,
            this, [this]() {
        loadRecords(1);
    });
    connect(m_keywordEdit, &QLineEdit::returnPressed,
            this, [this]() {
        loadRecords(1);
    });
    connect(m_resetButton, &QPushButton::clicked,
            this, [this]() {
        m_keywordEdit->clear();
        loadRecords(1);
    });
    connect(m_refreshButton, &QPushButton::clicked,
            this, [this]() {
        loadRecords(m_currentPage);
    });
    connect(m_prevButton, &QPushButton::clicked,
            this, [this]() {
        if (m_currentPage > 1)
            loadRecords(m_currentPage - 1);
    });
    connect(m_nextButton, &QPushButton::clicked,
            this, [this]() {
        if (m_currentPage < m_totalPages)
            loadRecords(m_currentPage + 1);
    });
}

void OverdueManagePage::refresh()
{
    loadRecords(1);
}

void OverdueManagePage::loadRecords(int page)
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

    const QString path = QStringLiteral("/api/overdue?%1")
                             .arg(query.toString(QUrl::FullyEncoded));
    m_summaryLabel->setText(QStringLiteral("加载中..."));

    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleRecordsReply(reply);
    });
}

void OverdueManagePage::handleRecordsReply(QNetworkReply *reply)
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
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载逾期记录失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorString));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(
        payload, &parseError);
    const QJsonObject response = document.isObject()
                                     ? document.object()
                                     : QJsonObject();
    const QString serverMessage = response.value(
                                      QStringLiteral("message")).toString();

    if (status != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载逾期记录失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载逾期记录失败"),
            QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    if (response.value(QStringLiteral("code")).toInt() != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载逾期记录失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("加载逾期记录失败。")
                : serverMessage);
        return;
    }

    const QJsonObject data = response.value(
                                 QStringLiteral("data")).toObject();
    m_currentPage = qMax(1, data.value(
                                QStringLiteral("page")).toInt(1));
    m_pageSize = qMax(1, data.value(
                           QStringLiteral("page_size")).toInt(10));
    m_total = qMax(0, data.value(QStringLiteral("total")).toInt());

    int totalPages = data.value(
                         QStringLiteral("total_pages")).toInt();
    if (totalPages <= 0 && m_total > 0)
        totalPages = (m_total + m_pageSize - 1) / m_pageSize;
    m_totalPages = qMax(0, totalPages);

    if (m_currentPage > 1
        && m_currentPage > qMax(1, m_totalPages)) {
        loadRecords(qMax(1, m_totalPages));
        return;
    }

    fillTable(data.value(QStringLiteral("items")).toArray());
    m_summaryLabel->setText(
        QStringLiteral("共 %1 条逾期记录").arg(m_total));
    m_pageLabel->setText(
        QStringLiteral("第 %1 / %2 页")
            .arg(m_currentPage)
            .arg(qMax(1, m_totalPages)));
    m_prevButton->setEnabled(m_currentPage > 1);
    m_nextButton->setEnabled(m_totalPages > 0
                             && m_currentPage < m_totalPages);
}

void OverdueManagePage::fillTable(const QJsonArray &items)
{
    m_recordTable->clearContents();
    m_recordTable->setRowCount(items.size());

    auto makeItem = [](const QString &text) {
        auto *item = new QTableWidgetItem(text);
        item->setTextAlignment(Qt::AlignCenter);
        return item;
    };

    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject record = items.at(row).toObject();
        const int borrowId = record.value(
                                 QStringLiteral("borrow_id")).toInt();
        const QString username = record.value(
                                     QStringLiteral("username")).toString();
        const QString realName = record.value(
                                     QStringLiteral("real_name")).toString();
        const QString bookTitle = record.value(
                                      QStringLiteral("book_title")).toString();
        const int overdueDays = record.value(
                                    QStringLiteral("overdue_days")).toInt(0);

        QString readerText;
        if (!realName.isEmpty() && !username.isEmpty())
            readerText = QStringLiteral("%1（%2）").arg(realName, username);
        else if (!realName.isEmpty())
            readerText = realName;
        else
            readerText = username;
        if (readerText.isEmpty())
            readerText = QStringLiteral("—");

        QTableWidgetItem *idItem = makeItem(QString::number(borrowId));
        idItem->setData(Qt::UserRole, borrowId);
        m_recordTable->setItem(row, 0, idItem);
        m_recordTable->setItem(row, 1, makeItem(readerText));
        m_recordTable->setItem(row, 2, makeItem(bookTitle));
        m_recordTable->setItem(
            row, 3, makeItem(record.value(
                       QStringLiteral("borrow_date")).toString()));
        m_recordTable->setItem(
            row, 4, makeItem(record.value(
                       QStringLiteral("due_date")).toString()));

        QTableWidgetItem *daysItem = makeItem(
            QStringLiteral("%1 天").arg(overdueDays));
        daysItem->setForeground(QColor(QStringLiteral("#C0392B")));
        QFont boldFont = daysItem->font();
        boldFont.setBold(true);
        daysItem->setFont(boldFont);
        m_recordTable->setItem(row, 5, daysItem);

        auto *returnButton = new QPushButton(
            QStringLiteral("归还"), this);
        returnButton->setToolTip(
            QStringLiteral("该记录已逾期 %1 天，请确认归还")
                .arg(overdueDays));
        QPointer<QPushButton> buttonPtr(returnButton);
        connect(returnButton, &QPushButton::clicked,
                this, [this, borrowId, readerText, bookTitle,
                       buttonPtr]() {
            returnRecord(borrowId, readerText, bookTitle, buttonPtr);
        });
        m_recordTable->setCellWidget(row, 6, returnButton);
    }
}

void OverdueManagePage::returnRecord(int borrowId,
                                     const QString &readerText,
                                     const QString &bookTitle,
                                     QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;

    QMessageBox confirm(QMessageBox::Question, QStringLiteral("确认归还"),
                        QStringLiteral("确认读者 %1 已归还《%2》吗？\n"
                                       "归还后图书可借库存会自动恢复，"
                                       "该条逾期记录也会从本页移除。")
                            .arg(readerText, bookTitle),
                        QMessageBox::NoButton, this);
    confirm.setTextFormat(Qt::PlainText);
    QPushButton *returnButton = confirm.addButton(
        QStringLiteral("确认归还"), QMessageBox::AcceptRole);
    confirm.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    confirm.setDefaultButton(returnButton);
    confirm.exec();
    if (confirm.clickedButton() != returnButton)
        return;

    if (button) {
        button->setEnabled(false);
        button->setText(QStringLiteral("归还中..."));
    }

    const QString path = QStringLiteral(
                             "/api/borrow-records/%1/return").arg(borrowId);
    QNetworkReply *reply = m_apiClient->post(path, QJsonObject());
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, button]() {
        handleReturnReply(reply, button);
    });
}

void OverdueManagePage::handleReturnReply(QNetworkReply *reply,
                                          QPointer<QPushButton> button)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(
                           QNetworkRequest::HttpStatusCodeAttribute)
                           .toInt();
    const QString errorString = reply->errorString();
    reply->deleteLater();

    auto restoreButton = [button]() {
        if (button) {
            button->setEnabled(true);
            button->setText(QStringLiteral("归还"));
        }
    };

    if (status == 401) {
        restoreButton();
        return;
    }

    if (status == 0) {
        restoreButton();
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("归还失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorString));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(
        payload, &parseError);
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
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("归还失败"),
            serverMessage.isEmpty()
                ? (status != 200
                       ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                       : QStringLiteral("服务器返回的数据格式不正确。"))
                : serverMessage);
        if (status == 400 || status == 404)
            loadRecords(m_currentPage);
        return;
    }

    const QJsonObject data = response.value(
                                 QStringLiteral("data")).toObject();
    const QString returnDate = data.value(
                                   QStringLiteral("return_date")).toString();

    QString message = serverMessage.isEmpty()
                          ? QStringLiteral("归还成功")
                          : serverMessage;
    if (!returnDate.isEmpty())
        message += QStringLiteral("\n归还日期：%1").arg(returnDate);
    message += QStringLiteral(
        "\n图书可借库存已恢复，该条逾期记录已移除。");
    showPlainMessage(this, QMessageBox::Information,
                     QStringLiteral("归还成功"), message);

    emit bookReturned();
    loadRecords(m_currentPage);
}
