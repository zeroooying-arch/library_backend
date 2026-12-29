#include "borrowmanagepage.h"
#include "apiclient.h"

#include <QAbstractItemView>
#include <QComboBox>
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
#include <QTableWidgetItem>
#include <QUrlQuery>
#include <QVBoxLayout>
#include "statustagdelegate.h"
#include "emptytablehelper.h"

namespace {

void showPlainMessage(QWidget *parent, QMessageBox::Icon icon,
                      const QString &title, const QString &text)
{
    QMessageBox box(icon, title, text, QMessageBox::Ok, parent);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

} // namespace

BorrowManagePage::BorrowManagePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_keywordEdit(new QLineEdit(this))
    , m_statusCombo(new QComboBox(this))
    , m_searchButton(new QPushButton(QStringLiteral("搜索"), this))
    , m_resetButton(new QPushButton(QStringLiteral("重置"), this))
    , m_refreshButton(new QPushButton(QStringLiteral("刷新"), this))
    , m_recordTable(new QTableWidget(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 条记录"), this))
    , m_prevButton(new QPushButton(QStringLiteral("上一页"), this))
    , m_nextButton(new QPushButton(QStringLiteral("下一页"), this))
    , m_pageLabel(new QLabel(QStringLiteral("第 1 / 1 页"), this))
{
    auto *titleLabel = new QLabel(QStringLiteral("借阅管理"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    m_refreshButton->setMinimumWidth(90);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_refreshButton);

    m_keywordEdit->setPlaceholderText(
        QStringLiteral("搜索读者姓名/账号、书名"));

    m_statusCombo->addItem(QStringLiteral("待归还"),
                           QStringLiteral("borrowing"));
    m_statusCombo->addItem(QStringLiteral("全部记录"), QString());
    m_statusCombo->addItem(QStringLiteral("已归还"),
                           QStringLiteral("returned"));
    m_statusCombo->setMinimumWidth(130);

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(m_keywordEdit, 1);
    filterLayout->addWidget(m_statusCombo);
    filterLayout->addWidget(m_searchButton);
    filterLayout->addWidget(m_resetButton);

    m_recordTable->setColumnCount(10);
    m_recordTable->setHorizontalHeaderLabels({
        QStringLiteral("借阅编号"),
        QStringLiteral("读者"),
        QStringLiteral("书名"),
        QStringLiteral("借阅日期"),
        QStringLiteral("应还日期"),
        QStringLiteral("归还日期"),
        QStringLiteral("状态"),
        QStringLiteral("逾期天数"),
        QStringLiteral("续借次数"),
        QStringLiteral("操作"),
    });
    m_recordTable->setItemDelegateForColumn(6, new StatusTagDelegate(m_recordTable));
    new EmptyTableHelper(m_recordTable,
                         QStringLiteral("暂无借阅记录"),
                         QStringLiteral("调整关键词或状态筛选"));
    m_recordTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recordTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recordTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_recordTable->setAlternatingRowColors(true);
    m_recordTable->verticalHeader()->setVisible(false);
    m_recordTable->verticalHeader()->setDefaultSectionSize(42);
    m_recordTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_recordTable->horizontalHeader()->setSectionResizeMode(
        9, QHeaderView::Fixed);
    m_recordTable->setColumnWidth(9, 110);
    m_recordTable->setStyleSheet(QStringLiteral(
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
    connect(m_statusCombo, &QComboBox::currentIndexChanged,
            this, [this](int) {
        loadRecords(1);
    });
    connect(m_resetButton, &QPushButton::clicked,
            this, [this]() {
        {
            const QSignalBlocker keywordBlocker(m_keywordEdit);
            const QSignalBlocker statusBlocker(m_statusCombo);
            m_keywordEdit->clear();
            m_statusCombo->setCurrentIndex(0);
        }
        loadRecords(1);
    });
    connect(m_refreshButton, &QPushButton::clicked,
            this, [this]() {
        loadRecords(1);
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

void BorrowManagePage::refresh()
{
    loadRecords(1);
}

void BorrowManagePage::loadRecords(int page)
{
    if (!m_apiClient)
        return;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("page"), QString::number(page));
    query.addQueryItem(QStringLiteral("page_size"),
                       QString::number(m_pageSize));

    const QString status = m_statusCombo->currentData().toString();
    if (!status.isEmpty())
        query.addQueryItem(QStringLiteral("status"), status);

    const QString keyword = m_keywordEdit->text().trimmed();
    if (!keyword.isEmpty())
        query.addQueryItem(QStringLiteral("keyword"), keyword);

    const QString path = QStringLiteral("/api/borrow-records?%1")
                             .arg(query.toString(QUrl::FullyEncoded));

    m_summaryLabel->setText(QStringLiteral("加载中..."));

    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleRecordsReply(reply);
    });
}

void BorrowManagePage::handleRecordsReply(QNetworkReply *reply)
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
            QStringLiteral("加载借阅记录失败"),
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
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载借阅记录失败"),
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
            QStringLiteral("加载借阅记录失败"),
            QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    if (response.value(QStringLiteral("code")).toInt() != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载借阅记录失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("加载借阅记录失败。")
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

    if (m_currentPage > 1
        && m_currentPage > qMax(1, m_totalPages)) {
        loadRecords(qMax(1, m_totalPages));
        return;
    }

    fillTable(data.value(QStringLiteral("items")).toArray());

    m_summaryLabel->setText(
        QStringLiteral("共 %1 条记录").arg(m_total));
    m_pageLabel->setText(
        QStringLiteral("第 %1 / %2 页")
            .arg(m_currentPage)
            .arg(qMax(1, m_totalPages)));

    m_prevButton->setEnabled(m_currentPage > 1);
    m_nextButton->setEnabled(m_totalPages > 0
                             && m_currentPage < m_totalPages);
}

void BorrowManagePage::fillTable(const QJsonArray &items)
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
        const QString recordStatus = record.value(
                                         QStringLiteral("status")).toString();
        const int overdueDays = record.value(
                                    QStringLiteral("overdue_days")).toInt(0);

        QString readerText;
        if (!realName.isEmpty() && !username.isEmpty()) {
            readerText = QStringLiteral("%1（%2）")
                             .arg(realName, username);
        } else if (!realName.isEmpty()) {
            readerText = realName;
        } else {
            readerText = username;
        }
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

        const QString returnDate = record.value(
                                       QStringLiteral("return_date")).toString();
        m_recordTable->setItem(
            row, 5, makeItem(returnDate.isEmpty()
                                 ? QStringLiteral("—")
                                 : returnDate));

        QString statusText = recordStatus;
        if (recordStatus == QLatin1String("borrowing"))
            statusText = QStringLiteral("借阅中");
        else if (recordStatus == QLatin1String("returned"))
            statusText = QStringLiteral("已归还");
        m_recordTable->setItem(row, 6, makeItem(statusText));

        m_recordTable->setItem(
            row, 7, makeItem(QStringLiteral("%1 天").arg(overdueDays)));
        m_recordTable->setItem(
            row, 8, makeItem(QString::number(
                       record.value(QStringLiteral("renew_count")).toInt(0))));

        if (recordStatus == QLatin1String("borrowing")) {
            auto *returnButton = new QPushButton(
                QStringLiteral("归还"), this);
            if (overdueDays > 0) {
                returnButton->setToolTip(
                    QStringLiteral("该记录已逾期 %1 天，请确认归还")
                        .arg(overdueDays));
            } else {
                returnButton->setToolTip(QStringLiteral("确认归还该图书"));
            }

            QPointer<QPushButton> buttonPtr(returnButton);
            connect(returnButton, &QPushButton::clicked,
                    this, [this, borrowId, readerText, bookTitle,
                           buttonPtr]() {
                returnRecord(borrowId, readerText, bookTitle, buttonPtr);
            });
            m_recordTable->setCellWidget(row, 9, returnButton);
        } else {
            m_recordTable->setItem(row, 9, makeItem(QStringLiteral("—")));
        }
    }
}

void BorrowManagePage::returnRecord(int borrowId, const QString &readerText,
                                    const QString &bookTitle,
                                    QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;

    QMessageBox confirm(QMessageBox::Question, QStringLiteral("确认归还"),
                        QStringLiteral("确认读者 %1 已归还《%2》吗？\n"
                                       "归还后图书可借库存会自动恢复。")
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

    const QString path = QStringLiteral("/api/borrow-records/%1/return")
                             .arg(borrowId);
    QNetworkReply *reply = m_apiClient->post(path, QJsonObject());

    connect(reply, &QNetworkReply::finished,
            this, [this, reply, button]() {
        handleReturnReply(reply, button);
    });
}

void BorrowManagePage::handleReturnReply(QNetworkReply *reply,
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

    const QJsonObject data = response.value(QStringLiteral("data")).toObject();
    const QString returnDate = data.value(
                                   QStringLiteral("return_date")).toString();

    QString message = serverMessage.isEmpty()
                          ? QStringLiteral("归还成功")
                          : serverMessage;
    if (!returnDate.isEmpty())
        message += QStringLiteral("\n归还日期：%1").arg(returnDate);
    message += QStringLiteral("\n图书可借库存已恢复，借阅记录已转入已归还。");
    showPlainMessage(this, QMessageBox::Information,
                     QStringLiteral("归还成功"), message);

    emit bookReturned();
    loadRecords(m_currentPage);
}
