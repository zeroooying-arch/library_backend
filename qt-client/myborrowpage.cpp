#include "myborrowpage.h"
#include "apiclient.h"

#include <QAbstractItemView>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QFont>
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
#include <QStringList>
#include <QTableWidget>
#include <QUrlQuery>
#include <QVBoxLayout>
#include "statustagdelegate.h"
#include "emptytablehelper.h"

MyBorrowPage::MyBorrowPage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_statusCombo(new QComboBox(this))
    , m_refreshButton(new QPushButton(QStringLiteral("刷新"), this))
    , m_recordTable(new QTableWidget(this))
    , m_dueReminderLabel(new QLabel(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 条记录"), this))
    , m_prevButton(new QPushButton(QStringLiteral("上一页"), this))
    , m_nextButton(new QPushButton(QStringLiteral("下一页"), this))
    , m_pageLabel(new QLabel(QStringLiteral("第 1 / 1 页"), this))
{
    auto *titleLabel = new QLabel(QStringLiteral("我的借阅"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    m_dueReminderLabel->setObjectName(QStringLiteral("dueReminderLabel"));
    m_dueReminderLabel->setWordWrap(true);
    setDueReminderText(QStringLiteral("借阅提醒：加载中…"),
                       QStringLiteral("calm"));

    m_statusCombo->addItem(QStringLiteral("当前借阅"),
                           QStringLiteral("borrowing"));
    m_statusCombo->addItem(QStringLiteral("历史借阅"),
                           QStringLiteral("returned"));
    m_statusCombo->addItem(QStringLiteral("全部记录"), QString());
    m_statusCombo->setMinimumWidth(140);

    auto *statusLabel = new QLabel(QStringLiteral("状态："), this);

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(statusLabel);
    filterLayout->addWidget(m_statusCombo);
    filterLayout->addStretch();
    filterLayout->addWidget(m_refreshButton);

    m_recordTable->setColumnCount(8);
    m_recordTable->setHorizontalHeaderLabels({
        QStringLiteral("书名"),
        QStringLiteral("借阅日期"),
        QStringLiteral("应还日期"),
        QStringLiteral("归还日期"),
        QStringLiteral("状态"),
        QStringLiteral("逾期天数"),
        QStringLiteral("续借次数"),
        QStringLiteral("操作"),
    });
    m_recordTable->setItemDelegateForColumn(4, new StatusTagDelegate(m_recordTable));
    new EmptyTableHelper(m_recordTable,
                         QStringLiteral("暂无借阅记录"),
                         QStringLiteral("当前筛选条件下没有借阅记录"));
    m_recordTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recordTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recordTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_recordTable->setAlternatingRowColors(true);
    m_recordTable->verticalHeader()->setVisible(false);
    m_recordTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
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
    rootLayout->addWidget(titleLabel);
    rootLayout->addWidget(m_dueReminderLabel);
    rootLayout->addLayout(filterLayout);
    rootLayout->addWidget(m_recordTable, 1);
    rootLayout->addLayout(pagerLayout);

    connect(m_statusCombo, &QComboBox::currentIndexChanged,
            this, [this](int) {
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

void MyBorrowPage::refresh()
{
    loadRecords(1);
}

void MyBorrowPage::loadRecords(int page)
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

    const QString path = QStringLiteral("/api/borrow-records/my?%1")
                             .arg(query.toString(QUrl::FullyEncoded));

    m_summaryLabel->setText(QStringLiteral("加载中..."));
    setDueReminderText(QStringLiteral("借阅提醒：正在检查即将到期和逾期图书…"),
                       QStringLiteral("calm"));

    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleRecordsReply(reply);
    });
}

void MyBorrowPage::handleRecordsReply(QNetworkReply *reply)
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
        setDueReminderText(QStringLiteral("借阅提醒：暂时无法获取当前借阅记录。"),
                           QStringLiteral("calm"));
        QMessageBox::warning(
            this, QStringLiteral("加载借阅记录失败"),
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
        setDueReminderText(QStringLiteral("借阅提醒：暂时无法获取当前借阅记录。"),
                           QStringLiteral("calm"));
        QMessageBox::warning(
            this, QStringLiteral("加载借阅记录失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        setDueReminderText(QStringLiteral("借阅提醒：暂时无法获取当前借阅记录。"),
                           QStringLiteral("calm"));
        QMessageBox::warning(
            this, QStringLiteral("加载借阅记录失败"),
            QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    if (response.value(QStringLiteral("code")).toInt() != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        setDueReminderText(QStringLiteral("借阅提醒：暂时无法获取当前借阅记录。"),
                           QStringLiteral("calm"));
        QMessageBox::warning(
            this, QStringLiteral("加载借阅记录失败"),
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

void MyBorrowPage::fillTable(const QJsonArray &items)
{
    m_recordTable->clearContents();
    m_recordTable->setRowCount(items.size());

    auto makeItem = [](const QString &text) {
        auto *item = new QTableWidgetItem(text);
        item->setTextAlignment(Qt::AlignCenter);
        return item;
    };

    const QDate today = QDate::currentDate();
    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject record = items.at(row).toObject();
        const int borrowId = record.value(
                                 QStringLiteral("borrow_id")).toInt();
        const QString recordStatus = record.value(
                                         QStringLiteral("status")).toString();
        const int overdueDays = record.value(
                                    QStringLiteral("overdue_days")).toInt(0);

        QTableWidgetItem *titleItem = makeItem(
            record.value(QStringLiteral("book_title")).toString());
        titleItem->setData(Qt::UserRole, borrowId);
        m_recordTable->setItem(row, 0, titleItem);

        m_recordTable->setItem(
            row, 1, makeItem(record.value(
                       QStringLiteral("borrow_date")).toString()));

        const bool isBorrowing = recordStatus == QLatin1String("borrowing");
        const QString dueDate = record.value(
            QStringLiteral("due_date")).toString();
        const QDate parsedDueDate = QDate::fromString(dueDate, Qt::ISODate);
        const int daysLeft = parsedDueDate.isValid()
                                 ? int(today.daysTo(parsedDueDate))
                                 : 0;
        const bool isOverdue =
            isBorrowing
            && (overdueDays > 0
                || (parsedDueDate.isValid() && daysLeft < 0));
        const bool isDueSoon =
            isBorrowing && !isOverdue && parsedDueDate.isValid()
            && daysLeft <= 3;

        QTableWidgetItem *dueItem = makeItem(dueDate);
        if (isOverdue) {
            dueItem->setForeground(QColor(QStringLiteral("#B91C1C")));
            dueItem->setBackground(QColor(QStringLiteral("#FEE2E2")));
            dueItem->setToolTip(
                overdueDays > 0
                    ? QStringLiteral("已逾期 %1 天，请尽快归还").arg(overdueDays)
                    : QStringLiteral("已逾期，请尽快归还"));
        } else if (isDueSoon) {
            dueItem->setForeground(QColor(QStringLiteral("#B45309")));
            dueItem->setBackground(QColor(QStringLiteral("#FEF3C7")));
            dueItem->setToolTip(
                daysLeft == 0
                    ? QStringLiteral("今天到期")
                    : QStringLiteral("还有 %1 天到期").arg(daysLeft));
        }
        m_recordTable->setItem(row, 2, dueItem);

        const QString returnDate = record.value(
                                       QStringLiteral("return_date")).toString();
        m_recordTable->setItem(
            row, 3, makeItem(returnDate.isEmpty()
                                 ? QStringLiteral("—")
                                 : returnDate));

        QString statusText = recordStatus;
        if (isBorrowing) {
            if (isOverdue)
                statusText = QStringLiteral("已逾期");
            else if (isDueSoon)
                statusText = QStringLiteral("即将到期");
            else
                statusText = QStringLiteral("借阅中");
        } else if (recordStatus == QLatin1String("returned")) {
            statusText = QStringLiteral("已归还");
        }
        m_recordTable->setItem(row, 4, makeItem(statusText));

        QTableWidgetItem *overdueItem =
            makeItem(QStringLiteral("%1 天").arg(overdueDays));
        if (overdueDays > 0)
            overdueItem->setForeground(QColor(QStringLiteral("#B91C1C")));
        m_recordTable->setItem(row, 5, overdueItem);
        m_recordTable->setItem(
            row, 6, makeItem(QString::number(
                       record.value(QStringLiteral("renew_count")).toInt(0))));

        if (isBorrowing) {
            auto *renewButton = new QPushButton(QStringLiteral("续借"), this);
            renewButton->setEnabled(!isOverdue);
            if (isOverdue)
                renewButton->setToolTip(QStringLiteral("图书已逾期，请先归还"));

            QPointer<QPushButton> buttonPtr(renewButton);
            connect(renewButton, &QPushButton::clicked,
                    this, [this, borrowId, buttonPtr]() {
                renewRecord(borrowId, buttonPtr);
            });

            auto *returnButton = new QPushButton(QStringLiteral("归还"), this);
            returnButton->setToolTip(QStringLiteral("请携带图书到管理员处办理归还"));
            connect(returnButton, &QPushButton::clicked, this, [this]() {
                QMessageBox::information(
                    this, QStringLiteral("归还图书"),
                    QStringLiteral("请携带图书到管理员处，由管理员确认归还后，记录才会变为已归还"));
            });

            auto *actionWidget = new QWidget(this);
            auto *actionLayout = new QHBoxLayout(actionWidget);
            actionLayout->setContentsMargins(4, 0, 4, 0);
            actionLayout->setSpacing(6);
            actionLayout->addWidget(renewButton);
            actionLayout->addWidget(returnButton);
            m_recordTable->setCellWidget(row, 7, actionWidget);
        } else {
            m_recordTable->setItem(row, 7, makeItem(QStringLiteral("—")));
        }
    }

    updateDueReminder(items);
}

void MyBorrowPage::updateDueReminder(const QJsonArray &items)
{
    const QDate today = QDate::currentDate();
    QStringList parts;
    int soonCount = 0;
    int overdueCount = 0;
    int borrowingCount = 0;

    for (const QJsonValue &value : items) {
        const QJsonObject record = value.toObject();
        if (record.value(QStringLiteral("status")).toString()
            != QLatin1String("borrowing")) {
            continue;
        }
        ++borrowingCount;
        const int overdueDays =
            record.value(QStringLiteral("overdue_days")).toInt(0);
        const QDate dueDate = QDate::fromString(
            record.value(QStringLiteral("due_date")).toString(), Qt::ISODate);
        const int daysLeft = dueDate.isValid()
                                 ? int(today.daysTo(dueDate))
                                 : 0;
        const bool isOverdue =
            overdueDays > 0 || (dueDate.isValid() && daysLeft < 0);
        const bool isDueSoon =
            !isOverdue && dueDate.isValid() && daysLeft <= 3;
        if (!isOverdue && !isDueSoon)
            continue;

        const QString title =
            record.value(QStringLiteral("book_title")).toString();
        if (isOverdue)
            ++overdueCount;
        else
            ++soonCount;

        if (parts.size() < 3) {
            if (isOverdue) {
                const int days = overdueDays > 0 ? overdueDays : -daysLeft;
                parts.append(QStringLiteral("《%1》已逾期 %2 天")
                                 .arg(title)
                                 .arg(days));
            } else if (daysLeft == 0) {
                parts.append(QStringLiteral("《%1》今天到期").arg(title));
            } else {
                parts.append(QStringLiteral("《%1》还有 %2 天到期")
                                 .arg(title)
                                 .arg(daysLeft));
            }
        }
    }

    if (overdueCount == 0 && soonCount == 0) {
        setDueReminderText(
            borrowingCount > 0
                ? QStringLiteral("借阅提醒：当前没有即将到期或逾期的图书。")
                : QStringLiteral("借阅提醒：当前筛选条件下没有借阅中的图书。"),
            QStringLiteral("calm"));
        return;
    }

    QString text = QStringLiteral("借阅提醒：") + parts.join(QStringLiteral("；"));
    if (parts.size() < soonCount + overdueCount)
        text += QStringLiteral(" 等");
    setDueReminderText(text, overdueCount > 0 ? QStringLiteral("overdue")
                                              : QStringLiteral("soon"));
}

void MyBorrowPage::setDueReminderText(const QString &text,
                                      const QString &state)
{
    if (!m_dueReminderLabel)
        return;

    m_dueReminderLabel->setText(text);
    QString background = QStringLiteral("#F8FAFC");
    QString border = QStringLiteral("#E2E8F0");
    QString color = QStringLiteral("#64748B");
    if (state == QLatin1String("soon")) {
        background = QStringLiteral("#FFFBEB");
        border = QStringLiteral("#FCD34D");
        color = QStringLiteral("#B45309");
    } else if (state == QLatin1String("overdue")) {
        background = QStringLiteral("#FEF2F2");
        border = QStringLiteral("#FCA5A5");
        color = QStringLiteral("#B91C1C");
    }
    m_dueReminderLabel->setStyleSheet(
        QStringLiteral("QLabel#dueReminderLabel {"
                       " background-color: %1;"
                       " border: 1px solid %2;"
                       " border-radius: 6px;"
                       " padding: 6px 10px;"
                       " color: %3;"
                       "}")
            .arg(background, border, color));
}

void MyBorrowPage::renewRecord(int borrowId,
                               QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;

    if (button) {
        button->setEnabled(false);
        button->setText(QStringLiteral("续借中..."));
    }

    const QString path = QStringLiteral("/api/borrow-records/%1/renew")
                             .arg(borrowId);
    QNetworkReply *reply = m_apiClient->post(path, QJsonObject());

    connect(reply, &QNetworkReply::finished,
            this, [this, reply, button]() {
        handleRenewReply(reply, button);
    });
}

void MyBorrowPage::handleRenewReply(QNetworkReply *reply,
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
            button->setText(QStringLiteral("续借"));
        }
    };

    if (status == 401) {
        restoreButton();
        return;
    }

    if (status == 0) {
        restoreButton();
        QMessageBox::warning(
            this, QStringLiteral("续借失败"),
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
            this, QStringLiteral("续借失败"),
            serverMessage.isEmpty()
                ? (status != 200
                       ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                       : QStringLiteral("服务器返回的数据格式不正确。"))
                : serverMessage);
        return;
    }

    const QJsonObject data = response.value(QStringLiteral("data")).toObject();
    const QString dueDate = data.value(QStringLiteral("due_date")).toString();
    const int renewCount = data.value(
                               QStringLiteral("renew_count")).toInt();

    QMessageBox::information(
        this, QStringLiteral("续借成功"),
        QStringLiteral("%1\n新的应还日期：%2\n已续借次数：%3")
            .arg(serverMessage.isEmpty() ? QStringLiteral("续借成功")
                                         : serverMessage,
                 dueDate,
                 QString::number(renewCount)));

    loadRecords(m_currentPage);
}
