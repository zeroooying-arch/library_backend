#include "bookdetaildialog.h"
#include "apiclient.h"
#include "dialogchrome.h"

#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QVBoxLayout>

BookDetailDialog::BookDetailDialog(ApiClient *apiClient,
                                   int bookId,
                                   QWidget *parent)
    : QDialog(parent),
      m_apiClient(apiClient),
      m_bookId(bookId)
{
    setWindowTitle(QStringLiteral("图书详情"));
    setMinimumSize(560, 620);

    m_titleLabel = new QLabel(QStringLiteral("加载中..."), this);
    m_titleLabel->setObjectName(QStringLiteral("detailBookTitle"));
    m_titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_titleLabel->setWordWrap(true);

    auto *formLayout = new QFormLayout;
    formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout->setHorizontalSpacing(16);
    formLayout->setVerticalSpacing(10);

    auto addRow = [this, formLayout](const QString &caption,
                                     QLabel *&label) {
        label = new QLabel(QStringLiteral("—"), this);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        formLayout->addRow(caption, label);
    };

    addRow(QStringLiteral("作者："), m_authorLabel);
    addRow(QStringLiteral("分类："), m_categoryLabel);
    addRow(QStringLiteral("ISBN："), m_isbnLabel);
    addRow(QStringLiteral("出版社："), m_publisherLabel);
    addRow(QStringLiteral("出版日期："), m_publishDateLabel);
    addRow(QStringLiteral("价格："), m_priceLabel);
    addRow(QStringLiteral("馆藏总数："), m_totalStockLabel);
    addRow(QStringLiteral("当前可借："), m_availableStockLabel);
    addRow(QStringLiteral("状态："), m_statusLabel);

    auto *infoGroup = new QGroupBox(QStringLiteral("馆藏信息"), this);
    infoGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *infoLayout = new QVBoxLayout(infoGroup);
    infoLayout->addLayout(formLayout);

    m_descriptionLabel = new QLabel(QStringLiteral("加载中..."), this);
    m_descriptionLabel->setWordWrap(true);
    m_descriptionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *descriptionGroup =
        new QGroupBox(QStringLiteral("内容简介"), this);
    descriptionGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *descriptionLayout = new QVBoxLayout(descriptionGroup);
    descriptionLayout->addWidget(m_descriptionLabel);

    auto *buttonBox = new QDialogButtonBox(this);
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    closeButton->setObjectName(QStringLiteral("secondaryButton"));
    buttonBox->addButton(closeButton, QDialogButtonBox::RejectRole);
    m_borrowButton =
        new QPushButton(QStringLiteral("借阅这本书"), this);
    m_borrowButton->setEnabled(false);
    buttonBox->addButton(m_borrowButton, QDialogButtonBox::AcceptRole);

    connect(buttonBox, &QDialogButtonBox::rejected,
            this, &QDialog::reject);
    connect(m_borrowButton, &QPushButton::clicked,
            this, &BookDetailDialog::borrowBook);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(DialogChrome::makeHeader(
        this, QStringLiteral("图书详情"),
        QStringLiteral("查看馆藏信息、借阅状态与图书简介。")));
    auto *body = DialogChrome::makeBody(this);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 12);
    bodyLayout->setSpacing(14);
    bodyLayout->addWidget(m_titleLabel);
    bodyLayout->addWidget(infoGroup);
    bodyLayout->addWidget(descriptionGroup);
    bodyLayout->addStretch();
    rootLayout->addWidget(body, 1);
    rootLayout->addWidget(DialogChrome::makeFooter(this, buttonBox));

    loadBook();
}

void BookDetailDialog::loadBook()
{
    if (!m_apiClient)
        return;

    QNetworkReply *reply = m_apiClient->get(
        QStringLiteral("/api/books/%1").arg(m_bookId));

    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleBookReply(reply);
    });
}

void BookDetailDialog::handleBookReply(QNetworkReply *reply)
{
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    if (status == 401) {
        reject();
        return;
    }

    if (status == 0) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载详情失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorText));
        reject();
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
            QStringLiteral("加载详情失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        reject();
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载详情失败"),
            QStringLiteral("服务器返回的数据格式不正确"));
        reject();
        return;
    }

    if (root.value(QStringLiteral("code")).toInt(-1) != 200) {
        QMessageBox::warning(
            this,
            QStringLiteral("加载详情失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("服务器返回错误")
                : serverMessage);
        reject();
        return;
    }

    const QJsonObject book =
        root.value(QStringLiteral("data")).toObject();

    auto textOrDash = [](const QJsonValue &value) {
        const QString text = value.toString().trimmed();
        return text.isEmpty() ? QStringLiteral("—") : text;
    };

    m_titleLabel->setText(textOrDash(book.value(QStringLiteral("title"))));
    m_authorLabel->setText(textOrDash(book.value(QStringLiteral("author"))));
    m_categoryLabel->setText(
        textOrDash(book.value(QStringLiteral("category_name"))));
    m_isbnLabel->setText(textOrDash(book.value(QStringLiteral("isbn"))));
    m_publisherLabel->setText(
        textOrDash(book.value(QStringLiteral("publisher"))));
    m_publishDateLabel->setText(
        textOrDash(book.value(QStringLiteral("publish_date"))));

    const QJsonValue priceValue =
        book.value(QStringLiteral("price"));
    if (priceValue.isNull() || priceValue.isUndefined()) {
        m_priceLabel->setText(QStringLiteral("—"));
    } else {
        m_priceLabel->setText(
            QString::number(priceValue.toDouble(), 'f', 2)
            + QStringLiteral(" 元"));
    }

    m_totalStockLabel->setText(
        QStringLiteral("%1 本")
            .arg(book.value(QStringLiteral("total_stock")).toInt()));

    const int availableStock =
        book.value(QStringLiteral("available_stock")).toInt();
    m_availableStockLabel->setText(
        QStringLiteral("%1 本").arg(availableStock));

    const QString statusText =
        book.value(QStringLiteral("status")).toString();
    if (statusText == QStringLiteral("active"))
        m_statusLabel->setText(QStringLiteral("在架"));
    else if (statusText == QStringLiteral("off_shelf"))
        m_statusLabel->setText(QStringLiteral("已下架"));
    else if (statusText.isEmpty())
        m_statusLabel->setText(QStringLiteral("—"));
    else
        m_statusLabel->setText(statusText);

    const QString description =
        book.value(QStringLiteral("description")).toString().trimmed();
    m_descriptionLabel->setText(
        description.isEmpty() ? QStringLiteral("暂无简介") : description);

    if (statusText == QStringLiteral("active")
        && availableStock > 0) {
        m_borrowButton->setEnabled(true);
        m_borrowButton->setText(QStringLiteral("借阅这本书"));
    } else if (statusText == QStringLiteral("off_shelf")) {
        m_borrowButton->setEnabled(false);
        m_borrowButton->setText(QStringLiteral("已下架"));
    } else {
        m_borrowButton->setEnabled(false);
        m_borrowButton->setText(QStringLiteral("暂无可借"));
    }
}

void BookDetailDialog::borrowBook()
{
    if (!m_apiClient)
        return;

    m_borrowButton->setEnabled(false);
    m_borrowButton->setText(QStringLiteral("借阅中..."));

    QJsonObject body;
    body.insert(QStringLiteral("book_id"), m_bookId);

    QNetworkReply *reply = m_apiClient->post(
        QStringLiteral("/api/borrow-records"), body);

    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleBorrowReply(reply);
    });
}

void BookDetailDialog::handleBorrowReply(QNetworkReply *reply)
{
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    if (status == 401) {
        reject();
        return;
    }

    auto restoreButton = [this]() {
        m_borrowButton->setEnabled(true);
        m_borrowButton->setText(QStringLiteral("借阅这本书"));
    };

    if (status == 0) {
        QMessageBox::warning(
            this,
            QStringLiteral("借阅失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorText));
        restoreButton();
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
            QStringLiteral("借阅失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        restoreButton();
        return;
    }

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        QMessageBox::warning(
            this,
            QStringLiteral("借阅失败"),
            QStringLiteral("服务器返回的数据格式不正确"));
        restoreButton();
        return;
    }

    if (root.value(QStringLiteral("code")).toInt(-1) != 200) {
        QMessageBox::warning(
            this,
            QStringLiteral("借阅失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("服务器返回错误")
                : serverMessage);
        restoreButton();
        return;
    }

    const QJsonObject data =
        root.value(QStringLiteral("data")).toObject();
    const QString borrowDate =
        data.value(QStringLiteral("borrow_date")).toString();
    const QString dueDate =
        data.value(QStringLiteral("due_date")).toString();

    QMessageBox::information(
        this,
        QStringLiteral("借阅成功"),
        QStringLiteral("借阅成功！\n\n借阅日期：%1\n应还日期：%2")
            .arg(borrowDate, dueDate));

    accept();
    emit bookBorrowed();
}
