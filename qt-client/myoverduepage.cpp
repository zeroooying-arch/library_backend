#include "myoverduepage.h"
#include "apiclient.h"

#include <QAbstractItemView>
#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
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

MyOverduePage::MyOverduePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_refreshButton(new QPushButton(QStringLiteral("刷新"), this))
    , m_recordTable(new QTableWidget(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 条逾期记录"), this))
{
    auto *titleLabel = new QLabel(QStringLiteral("我的逾期"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *hintLabel = new QLabel(
        QStringLiteral("请尽快归还逾期图书；归还后记录会自动消失。"), this);
    hintLabel->setStyleSheet(QStringLiteral("color: #555555;"));

    m_refreshButton->setMinimumWidth(90);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addSpacing(16);
    titleLayout->addWidget(hintLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_refreshButton);

    m_recordTable->setColumnCount(6);
    m_recordTable->setHorizontalHeaderLabels({
        QStringLiteral("借阅编号"),
        QStringLiteral("书名"),
        QStringLiteral("借阅日期"),
        QStringLiteral("应还日期"),
        QStringLiteral("逾期天数"),
        QStringLiteral("状态"),
    });
    m_recordTable->setItemDelegateForColumn(5, new StatusTagDelegate(m_recordTable));
    new EmptyTableHelper(m_recordTable,
                         QStringLiteral("暂无逾期记录"),
                         QStringLiteral("当前没有逾期的借阅，请继续保持"));
    m_recordTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recordTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recordTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_recordTable->setAlternatingRowColors(true);
    m_recordTable->verticalHeader()->setVisible(false);
    m_recordTable->verticalHeader()->setDefaultSectionSize(42);
    m_recordTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);
    m_recordTable->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        "}"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(12);
    rootLayout->addLayout(titleLayout);
    rootLayout->addWidget(m_recordTable, 1);
    rootLayout->addWidget(m_summaryLabel);

    connect(m_refreshButton, &QPushButton::clicked,
            this, &MyOverduePage::loadRecords);
}

void MyOverduePage::refresh()
{
    loadRecords();
}

void MyOverduePage::loadRecords()
{
    if (!m_apiClient)
        return;

    m_summaryLabel->setText(QStringLiteral("加载中..."));
    QNetworkReply *reply = m_apiClient->get(
        QStringLiteral("/api/overdue/my"));
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleRecordsReply(reply);
    });
}

void MyOverduePage::handleRecordsReply(QNetworkReply *reply)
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

    if (status != 200
        || parseError.error != QJsonParseError::NoError
        || !document.isObject()
        || response.value(QStringLiteral("code")).toInt() != 200) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载逾期记录失败"),
            serverMessage.isEmpty()
                ? (status != 200
                       ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                       : QStringLiteral("服务器返回的数据格式不正确。"))
                : serverMessage);
        return;
    }

    const QJsonValue dataValue = response.value(QStringLiteral("data"));
    if (!dataValue.isArray()) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning,
            QStringLiteral("加载逾期记录失败"),
            QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    const QJsonArray items = dataValue.toArray();
    fillTable(items);
    m_summaryLabel->setText(
        QStringLiteral("共 %1 条逾期记录").arg(items.size()));
}

void MyOverduePage::fillTable(const QJsonArray &items)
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
        const int overdueDays = record.value(
                                    QStringLiteral("overdue_days")).toInt(0);

        QTableWidgetItem *idItem = makeItem(QString::number(borrowId));
        idItem->setData(Qt::UserRole, borrowId);
        m_recordTable->setItem(row, 0, idItem);
        m_recordTable->setItem(
            row, 1, makeItem(record.value(
                       QStringLiteral("book_title")).toString()));
        m_recordTable->setItem(
            row, 2, makeItem(record.value(
                       QStringLiteral("borrow_date")).toString()));
        m_recordTable->setItem(
            row, 3, makeItem(record.value(
                       QStringLiteral("due_date")).toString()));

        QTableWidgetItem *daysItem = makeItem(
            QStringLiteral("%1 天").arg(overdueDays));
        daysItem->setForeground(QColor(QStringLiteral("#C0392B")));
        daysItem->setFont([daysItem]() {
            QFont font = daysItem->font();
            font.setBold(true);
            return font;
        }());
        m_recordTable->setItem(row, 4, daysItem);

        QTableWidgetItem *statusItem = makeItem(QStringLiteral("已逾期"));
        statusItem->setForeground(QColor(QStringLiteral("#C0392B")));
        m_recordTable->setItem(row, 5, statusItem);
    }
}
