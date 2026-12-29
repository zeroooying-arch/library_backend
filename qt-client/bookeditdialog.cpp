#include "bookeditdialog.h"
#include "apiclient.h"
#include "dialogchrome.h"

#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

BookEditDialog::BookEditDialog(ApiClient *apiClient,
                               const QJsonArray &categories,
                               const QJsonObject &book,
                               QWidget *parent)
    : QDialog(parent)
    , m_apiClient(apiClient)
    , m_isEdit(!book.isEmpty())
    , m_bookId(book.value(QStringLiteral("book_id")).toInt())
    , m_titleEdit(new QLineEdit(this))
    , m_authorEdit(new QLineEdit(this))
    , m_isbnEdit(new QLineEdit(this))
    , m_categoryCombo(new QComboBox(this))
    , m_publisherEdit(new QLineEdit(this))
    , m_publishDateEdit(new QLineEdit(this))
    , m_priceEdit(new QLineEdit(this))
    , m_totalStockSpin(new QSpinBox(this))
    , m_statusCombo(new QComboBox(this))
    , m_descriptionEdit(new QPlainTextEdit(this))
    , m_saveButton(nullptr)
{
    setWindowTitle(m_isEdit ? QStringLiteral("编辑图书")
                            : QStringLiteral("新增图书"));
    setModal(true);
    setMinimumWidth(560);
    resize(600, 720);

    m_titleEdit->setMaxLength(200);
    m_authorEdit->setMaxLength(100);
    m_isbnEdit->setMaxLength(20);
    m_publisherEdit->setMaxLength(100);
    m_publishDateEdit->setMaxLength(10);
    m_publishDateEdit->setPlaceholderText(
        QStringLiteral("YYYY-MM-DD（可留空）"));
    m_priceEdit->setPlaceholderText(QStringLiteral("如 59.00（可留空）"));

    auto *priceValidator = new QDoubleValidator(0.0, 9999999.0, 2, this);
    priceValidator->setNotation(QDoubleValidator::StandardNotation);
    priceValidator->setLocale(QLocale::c());
    m_priceEdit->setValidator(priceValidator);

    m_totalStockSpin->setRange(0, 100000);
    m_totalStockSpin->setValue(0);

    for (const QJsonValue &value : categories) {
        const QJsonObject category = value.toObject();
        m_categoryCombo->addItem(
            category.value(QStringLiteral("category_name")).toString(),
            category.value(QStringLiteral("category_id")).toInt());
    }
    if (m_categoryCombo->count() == 0)
        m_categoryCombo->addItem(QStringLiteral("（暂无分类）"), 0);

    m_statusCombo->addItem(QStringLiteral("上架"), QStringLiteral("active"));
    m_statusCombo->addItem(QStringLiteral("已下架"),
                           QStringLiteral("off_shelf"));

    if (m_isEdit) {
        m_titleEdit->setText(
            book.value(QStringLiteral("title")).toString());
        m_authorEdit->setText(
            book.value(QStringLiteral("author")).toString());
        m_isbnEdit->setText(
            book.value(QStringLiteral("isbn")).toString());
        m_publisherEdit->setText(
            book.value(QStringLiteral("publisher")).toString());
        m_publishDateEdit->setText(
            book.value(QStringLiteral("publish_date")).toString());
        m_totalStockSpin->setValue(
            book.value(QStringLiteral("total_stock")).toInt());

        const QJsonValue priceValue = book.value(QStringLiteral("price"));
        if (!priceValue.isNull() && priceValue.isDouble()) {
            m_priceEdit->setText(
                QString::number(priceValue.toDouble(), 'f', 2));
        }

        const int categoryIndex = m_categoryCombo->findData(
            book.value(QStringLiteral("category_id")).toInt());
        if (categoryIndex >= 0)
            m_categoryCombo->setCurrentIndex(categoryIndex);

        const int statusIndex = m_statusCombo->findData(
            book.value(QStringLiteral("status")).toString());
        if (statusIndex >= 0)
            m_statusCombo->setCurrentIndex(statusIndex);

        m_descriptionEdit->setPlainText(
            book.value(QStringLiteral("description")).toString());
    }

    m_descriptionEdit->setMinimumHeight(100);
    m_descriptionEdit->setTabChangesFocus(true);

    auto *formLayout = new QFormLayout;
    formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout->setHorizontalSpacing(12);
    formLayout->setVerticalSpacing(10);
    formLayout->addRow(QStringLiteral("书名 *"), m_titleEdit);
    formLayout->addRow(QStringLiteral("作者 *"), m_authorEdit);
    formLayout->addRow(QStringLiteral("分类 *"), m_categoryCombo);
    formLayout->addRow(QStringLiteral("ISBN"), m_isbnEdit);
    formLayout->addRow(QStringLiteral("出版社"), m_publisherEdit);
    formLayout->addRow(QStringLiteral("出版日期"), m_publishDateEdit);
    formLayout->addRow(QStringLiteral("价格"), m_priceEdit);
    formLayout->addRow(QStringLiteral("总库存 *"), m_totalStockSpin);
    formLayout->addRow(QStringLiteral("状态"), m_statusCombo);
    formLayout->addRow(QStringLiteral("简介"), m_descriptionEdit);

    auto *formGroup = new QGroupBox(QStringLiteral("图书信息"), this);
    formGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *formGroupLayout = new QVBoxLayout(formGroup);
    formGroupLayout->addLayout(formLayout);

    auto *buttonBox = new QDialogButtonBox(this);
    m_saveButton = new QPushButton(QStringLiteral("保存"), this);
    m_saveButton->setDefault(true);
    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    cancelButton->setObjectName(QStringLiteral("secondaryButton"));
    buttonBox->addButton(m_saveButton, QDialogButtonBox::AcceptRole);
    buttonBox->addButton(cancelButton, QDialogButtonBox::RejectRole);

    connect(buttonBox, &QDialogButtonBox::accepted,
            this, &BookEditDialog::saveBook);
    connect(buttonBox, &QDialogButtonBox::rejected,
            this, &QDialog::reject);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(DialogChrome::makeHeader(
        this,
        m_isEdit ? QStringLiteral("编辑图书") : QStringLiteral("新增图书"),
        m_isEdit ? QStringLiteral("修改图书信息后点击保存。")
                 : QStringLiteral("填写图书信息，带 * 的为必填项。")));
    auto *body = DialogChrome::makeBody(this);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 12);
    bodyLayout->setSpacing(0);
    bodyLayout->addWidget(formGroup);
    bodyLayout->addStretch();
    rootLayout->addWidget(body, 1);
    rootLayout->addWidget(DialogChrome::makeFooter(this, buttonBox));

    if (m_isEdit) {
        m_titleEdit->setFocus();
        m_titleEdit->selectAll();
    } else {
        m_titleEdit->setFocus();
    }
}

void BookEditDialog::saveBook()
{
    const QString title = m_titleEdit->text().trimmed();
    if (title.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("请输入书名。"));
        m_titleEdit->setFocus();
        return;
    }

    const QString author = m_authorEdit->text().trimmed();
    if (author.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("请输入作者。"));
        m_authorEdit->setFocus();
        return;
    }

    const int categoryId = m_categoryCombo->currentData().toInt();
    if (categoryId <= 0) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("请选择图书分类。"));
        m_categoryCombo->setFocus();
        return;
    }

    const QString publishDate = m_publishDateEdit->text().trimmed();
    if (!publishDate.isEmpty()
        && !QDate::fromString(publishDate, QStringLiteral("yyyy-MM-dd"))
                .isValid()) {
        QMessageBox::warning(
            this, QStringLiteral("输入有误"),
            QStringLiteral("出版日期格式应为 YYYY-MM-DD。"));
        m_publishDateEdit->setFocus();
        return;
    }

    const QString priceText = m_priceEdit->text().trimmed();
    bool hasPrice = !priceText.isEmpty();
    double price = 0.0;
    if (hasPrice) {
        bool ok = false;
        price = priceText.toDouble(&ok);
        if (!ok || price < 0.0) {
            QMessageBox::warning(
                this, QStringLiteral("输入有误"),
                QStringLiteral("价格格式不正确，请输入非负数字。"));
            m_priceEdit->setFocus();
            return;
        }
    }

    const QString isbn = m_isbnEdit->text().trimmed();
    const QString publisher = m_publisherEdit->text().trimmed();
    const QString description = m_descriptionEdit->toPlainText().trimmed();

    QJsonObject body;
    body.insert(QStringLiteral("title"), title);
    body.insert(QStringLiteral("author"), author);
    body.insert(QStringLiteral("category_id"), categoryId);
    body.insert(QStringLiteral("total_stock"), m_totalStockSpin->value());

    if (m_isEdit) {
        body.insert(QStringLiteral("isbn"),
                    isbn.isEmpty() ? QJsonValue(QJsonValue::Null)
                                   : QJsonValue(isbn));
        body.insert(QStringLiteral("publisher"),
                    publisher.isEmpty() ? QJsonValue(QJsonValue::Null)
                                        : QJsonValue(publisher));
        body.insert(QStringLiteral("publish_date"),
                    publishDate.isEmpty() ? QJsonValue(QJsonValue::Null)
                                          : QJsonValue(publishDate));
        body.insert(QStringLiteral("price"),
                    hasPrice ? QJsonValue(price)
                             : QJsonValue(QJsonValue::Null));
        body.insert(QStringLiteral("description"),
                    description.isEmpty() ? QJsonValue(QJsonValue::Null)
                                          : QJsonValue(description));
        body.insert(QStringLiteral("status"),
                    m_statusCombo->currentData().toString());
    } else {
        if (!isbn.isEmpty())
            body.insert(QStringLiteral("isbn"), isbn);
        if (!publisher.isEmpty())
            body.insert(QStringLiteral("publisher"), publisher);
        if (!publishDate.isEmpty())
            body.insert(QStringLiteral("publish_date"), publishDate);
        if (hasPrice)
            body.insert(QStringLiteral("price"), price);
        if (!description.isEmpty())
            body.insert(QStringLiteral("description"), description);
    }

    if (m_saveButton) {
        m_saveButton->setEnabled(false);
        m_saveButton->setText(QStringLiteral("保存中..."));
    }

    QNetworkReply *reply = nullptr;
    if (m_isEdit) {
        const QString path = QStringLiteral("/api/books/%1").arg(m_bookId);
        reply = m_apiClient->put(path, body);
    } else {
        reply = m_apiClient->post(QStringLiteral("/api/books"), body);
    }

    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleSaveReply(reply);
    });
}

void BookEditDialog::handleSaveReply(QNetworkReply *reply)
{
    const QByteArray payload = reply->readAll();
    const int status = reply->attribute(
                           QNetworkRequest::HttpStatusCodeAttribute)
                           .toInt();
    const QString errorString = reply->errorString();
    reply->deleteLater();

    if (status == 401) {
        reject();
        return;
    }

    auto restoreSaveButton = [this]() {
        if (m_saveButton) {
            m_saveButton->setEnabled(true);
            m_saveButton->setText(QStringLiteral("保存"));
        }
    };

    if (status == 0) {
        restoreSaveButton();
        QMessageBox::warning(
            this, QStringLiteral("保存失败"),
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
        restoreSaveButton();
        QMessageBox::warning(
            this, QStringLiteral("保存失败"),
            serverMessage.isEmpty()
                ? (status != 200
                       ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                       : QStringLiteral("服务器返回的数据格式不正确。"))
                : serverMessage);
        return;
    }

    QMessageBox::information(
        this, QStringLiteral("保存成功"),
        serverMessage.isEmpty()
            ? (m_isEdit ? QStringLiteral("修改成功")
                        : QStringLiteral("添加成功"))
            : serverMessage);
    accept();
}
