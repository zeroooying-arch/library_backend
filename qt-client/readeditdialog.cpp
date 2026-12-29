#include "readeditdialog.h"
#include "apiclient.h"
#include "dialogchrome.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QVBoxLayout>

ReaderEditDialog::ReaderEditDialog(ApiClient *apiClient,
                                   const QJsonArray &readerTypes,
                                   const QJsonObject &reader,
                                   QWidget *parent)
    : QDialog(parent)
    , m_apiClient(apiClient)
    , m_readerTypes(readerTypes)
    , m_reader(reader)
    , m_isEdit(!reader.isEmpty())
    , m_userId(reader.value(QStringLiteral("user_id")).toInt())
    , m_usernameEdit(new QLineEdit(this))
    , m_passwordEdit(new QLineEdit(this))
    , m_confirmPasswordEdit(new QLineEdit(this))
    , m_realNameEdit(new QLineEdit(this))
    , m_readerTypeCombo(new QComboBox(this))
    , m_phoneEdit(new QLineEdit(this))
    , m_emailEdit(new QLineEdit(this))
    , m_saveButton(nullptr)
{
    setWindowTitle(m_isEdit ? QStringLiteral("编辑读者")
                            : QStringLiteral("新增读者"));
    setModal(true);
    setMinimumWidth(560);
    resize(600, 680);

    m_usernameEdit->setObjectName(QStringLiteral("readerUsernameEdit"));
    m_usernameEdit->setMaxLength(50);
    m_usernameEdit->setPlaceholderText(
        QStringLiteral("请输入登录账号，最多 50 个字符"));

    m_passwordEdit->setObjectName(QStringLiteral("readerPasswordEdit"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setMaxLength(32);
    m_passwordEdit->setPlaceholderText(QStringLiteral("6~32 位初始密码"));

    m_confirmPasswordEdit->setObjectName(
        QStringLiteral("readerConfirmPasswordEdit"));
    m_confirmPasswordEdit->setEchoMode(QLineEdit::Password);
    m_confirmPasswordEdit->setMaxLength(32);
    m_confirmPasswordEdit->setPlaceholderText(QStringLiteral("请再次输入初始密码"));

    m_realNameEdit->setObjectName(QStringLiteral("readerRealNameEdit"));
    m_realNameEdit->setMaxLength(50);
    m_realNameEdit->setPlaceholderText(QStringLiteral("请输入真实姓名"));

    m_readerTypeCombo->setObjectName(QStringLiteral("readerTypeCombo"));
    m_readerTypeCombo->addItem(QStringLiteral("请选择读者类型"), -1);
    for (const QJsonValue &value : m_readerTypes) {
        const QJsonObject type = value.toObject();
        m_readerTypeCombo->addItem(
            type.value(QStringLiteral("type_name")).toString(),
            type.value(QStringLiteral("reader_type_id")).toInt());
    }

    m_phoneEdit->setObjectName(QStringLiteral("readerPhoneEdit"));
    m_phoneEdit->setMaxLength(20);
    m_phoneEdit->setPlaceholderText(QStringLiteral("可选，最多 20 个字符"));

    m_emailEdit->setObjectName(QStringLiteral("readerEmailEdit"));
    m_emailEdit->setMaxLength(100);
    m_emailEdit->setPlaceholderText(QStringLiteral("可选，最多 100 个字符"));

    auto *formLayout = new QFormLayout;
    formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    formLayout->addRow(QStringLiteral("登录账号 *"), m_usernameEdit);
    formLayout->addRow(QStringLiteral("初始密码 *"), m_passwordEdit);
    formLayout->addRow(QStringLiteral("确认密码 *"), m_confirmPasswordEdit);
    formLayout->addRow(QStringLiteral("真实姓名 *"), m_realNameEdit);
    formLayout->addRow(QStringLiteral("读者类型 *"), m_readerTypeCombo);
    formLayout->addRow(QStringLiteral("手机号"), m_phoneEdit);
    formLayout->addRow(QStringLiteral("邮箱"), m_emailEdit);

    if (m_isEdit) {
        m_usernameEdit->setText(
            m_reader.value(QStringLiteral("username")).toString());
        m_usernameEdit->setReadOnly(true);
        formLayout->setRowVisible(1, false);
        formLayout->setRowVisible(2, false);

        m_realNameEdit->setText(
            m_reader.value(QStringLiteral("real_name")).toString());
        m_phoneEdit->setText(
            m_reader.value(QStringLiteral("phone")).toString());
        m_emailEdit->setText(
            m_reader.value(QStringLiteral("email")).toString());

        const int typeIndex = m_readerTypeCombo->findData(
            m_reader.value(QStringLiteral("reader_type_id")).toInt());
        if (typeIndex >= 0)
            m_readerTypeCombo->setCurrentIndex(typeIndex);
    }

    auto *formGroup = new QGroupBox(QStringLiteral("读者信息"), this);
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

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(DialogChrome::makeHeader(
        this,
        m_isEdit ? QStringLiteral("编辑读者") : QStringLiteral("新增读者"),
        m_isEdit ? QStringLiteral("更新读者资料与读者类型。")
                 : QStringLiteral("填写读者资料并设置初始密码，带 * 的为必填项。")));
    auto *body = DialogChrome::makeBody(this);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 12);
    bodyLayout->setSpacing(0);
    bodyLayout->addWidget(formGroup);
    bodyLayout->addStretch();
    rootLayout->addWidget(body, 1);
    rootLayout->addWidget(DialogChrome::makeFooter(this, buttonBox));

    connect(buttonBox, &QDialogButtonBox::accepted,
            this, &ReaderEditDialog::saveReader);
    connect(buttonBox, &QDialogButtonBox::rejected,
            this, &QDialog::reject);
}

void ReaderEditDialog::restoreSaveButton()
{
    if (m_saveButton) {
        m_saveButton->setEnabled(true);
        m_saveButton->setText(QStringLiteral("保存"));
    }
}

void ReaderEditDialog::saveReader()
{
    if (!m_apiClient)
        return;

    const QString username = m_usernameEdit->text().trimmed();
    if (username.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("请输入登录账号。"));
        m_usernameEdit->setFocus();
        return;
    }
    if (username.size() > 50) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("登录账号最多 50 个字符。"));
        m_usernameEdit->setFocus();
        return;
    }

    const QString password = m_passwordEdit->text();
    if (!m_isEdit) {
        if (password.size() < 6 || password.size() > 32) {
            QMessageBox::warning(
                this, QStringLiteral("输入有误"),
                QStringLiteral("初始密码长度必须为 6~32 位。"));
            m_passwordEdit->setFocus();
            return;
        }
        if (password != m_confirmPasswordEdit->text()) {
            QMessageBox::warning(this, QStringLiteral("输入有误"),
                                 QStringLiteral("两次输入的密码不一致。"));
            m_confirmPasswordEdit->setFocus();
            return;
        }
    }

    const QString realName = m_realNameEdit->text().trimmed();
    if (realName.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("请输入真实姓名。"));
        m_realNameEdit->setFocus();
        return;
    }
    if (realName.size() > 50) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("真实姓名最多 50 个字符。"));
        m_realNameEdit->setFocus();
        return;
    }

    const int readerTypeId = m_readerTypeCombo->currentData().toInt();
    if (readerTypeId <= 0) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("请选择读者类型。"));
        m_readerTypeCombo->setFocus();
        return;
    }

    const QString phone = m_phoneEdit->text().trimmed();
    if (phone.size() > 20) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("手机号最多 20 个字符。"));
        m_phoneEdit->setFocus();
        return;
    }

    const QString email = m_emailEdit->text().trimmed();
    if (email.size() > 100) {
        QMessageBox::warning(this, QStringLiteral("输入有误"),
                             QStringLiteral("邮箱最多 100 个字符。"));
        m_emailEdit->setFocus();
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("real_name"), realName);
    body.insert(QStringLiteral("reader_type_id"), readerTypeId);
    if (m_isEdit) {
        body.insert(QStringLiteral("phone"),
                    phone.isEmpty() ? QJsonValue(QJsonValue::Null)
                                    : QJsonValue(phone));
        body.insert(QStringLiteral("email"),
                    email.isEmpty() ? QJsonValue(QJsonValue::Null)
                                    : QJsonValue(email));
    } else {
        body.insert(QStringLiteral("username"), username);
        body.insert(QStringLiteral("password"), password);
        if (!phone.isEmpty())
            body.insert(QStringLiteral("phone"), phone);
        if (!email.isEmpty())
            body.insert(QStringLiteral("email"), email);
    }

    if (m_saveButton) {
        m_saveButton->setEnabled(false);
        m_saveButton->setText(QStringLiteral("保存中..."));
    }

    QNetworkReply *reply = nullptr;
    if (m_isEdit) {
        const QString path = QStringLiteral("/api/users/readers/%1").arg(m_userId);
        reply = m_apiClient->put(path, body);
    } else {
        reply = m_apiClient->post(QStringLiteral("/api/users/readers"), body);
    }

    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleSaveReply(reply);
    });
}

void ReaderEditDialog::handleSaveReply(QNetworkReply *reply)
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

    if (m_isEdit) {
        QMessageBox::information(
            this, QStringLiteral("保存成功"),
            serverMessage.isEmpty() ? QStringLiteral("修改成功")
                                    : serverMessage);
    } else {
        const QString successText = QStringLiteral(
            "读者「%1」已添加。\n\n初始密码：%2\n\n请将初始密码告知读者。")
                                        .arg(m_realNameEdit->text().trimmed(),
                                             m_passwordEdit->text());
        QMessageBox::information(this, QStringLiteral("添加成功"),
                                 successText);
    }
    accept();
}
