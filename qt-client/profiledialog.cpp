#include "profiledialog.h"
#include "apiclient.h"
#include "dialogchrome.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QString messageFromPayload(const QByteArray &payload)
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return QString();
    return document.object().value(QStringLiteral("message")).toString();
}

QString roleText(const QString &role)
{
    if (role == QLatin1String("reader"))
        return QStringLiteral("读者");
    if (role == QLatin1String("admin"))
        return QStringLiteral("管理员");
    return role;
}

QString statusText(const QString &status)
{
    if (status == QLatin1String("active"))
        return QStringLiteral("正常");
    if (status == QLatin1String("disabled"))
        return QStringLiteral("已停用");
    return status;
}

QString ruleSummary(const QJsonObject &rule)
{
    return QStringLiteral("%1：可借 %2 本，借期 %3 天，续借上限 %4 次")
        .arg(rule.value(QStringLiteral("type_name")).toString(),
             QString::number(rule.value(QStringLiteral("max_borrow_count")).toInt()),
             QString::number(rule.value(QStringLiteral("loan_days")).toInt()),
             QString::number(rule.value(QStringLiteral("max_renew_count")).toInt()));
}

} // namespace

ProfileDialog::ProfileDialog(ApiClient *apiClient, QWidget *parent)
    : QDialog(parent)
    , m_apiClient(apiClient)
    , m_usernameLabel(nullptr)
    , m_nameLabel(nullptr)
    , m_roleLabel(nullptr)
    , m_typeLabel(nullptr)
    , m_phoneLabel(nullptr)
    , m_emailLabel(nullptr)
    , m_statusLabel(nullptr)
    , m_createdLabel(nullptr)
    , m_loadStatusLabel(nullptr)
    , m_ruleLabel(nullptr)
    , m_oldPasswordEdit(nullptr)
    , m_newPasswordEdit(nullptr)
    , m_confirmPasswordEdit(nullptr)
    , m_changeButton(nullptr)
    , m_closeButton(nullptr)
{
    setWindowTitle(QStringLiteral("个人中心"));
    setMinimumWidth(640);

    auto addProfileRow = [this](QFormLayout *layout, const QString &caption,
                                QLabel *&label) {
        label = new QLabel(QStringLiteral("加载中..."), this);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addRow(caption, label);
    };

    auto *profileForm = new QFormLayout;
    profileForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    profileForm->setHorizontalSpacing(16);
    profileForm->setVerticalSpacing(8);
    addProfileRow(profileForm, QStringLiteral("用户名："), m_usernameLabel);
    addProfileRow(profileForm, QStringLiteral("真实姓名："), m_nameLabel);
    addProfileRow(profileForm, QStringLiteral("角色："), m_roleLabel);
    addProfileRow(profileForm, QStringLiteral("读者类型："), m_typeLabel);
    addProfileRow(profileForm, QStringLiteral("手机号："), m_phoneLabel);
    addProfileRow(profileForm, QStringLiteral("邮箱："), m_emailLabel);
    addProfileRow(profileForm, QStringLiteral("账号状态："), m_statusLabel);
    addProfileRow(profileForm, QStringLiteral("注册时间："), m_createdLabel);

    auto *profileGroup = new QGroupBox(QStringLiteral("账号资料"), this);
    profileGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *profileLayout = new QVBoxLayout(profileGroup);
    profileLayout->addLayout(profileForm);
    m_loadStatusLabel = new QLabel(this);
    m_loadStatusLabel->setWordWrap(true);
    m_loadStatusLabel->setStyleSheet(QStringLiteral("color: #B03A2E;"));
    m_loadStatusLabel->setVisible(false);
    profileLayout->addWidget(m_loadStatusLabel);

    m_ruleLabel = new QLabel(QStringLiteral("加载中..."), this);
    m_ruleLabel->setWordWrap(true);
    m_ruleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *ruleGroup = new QGroupBox(QStringLiteral("读者类型规则"), this);
    ruleGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *ruleLayout = new QVBoxLayout(ruleGroup);
    ruleLayout->addWidget(m_ruleLabel);

    auto *passwordForm = new QFormLayout;
    passwordForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    passwordForm->setHorizontalSpacing(16);
    passwordForm->setVerticalSpacing(8);

    m_oldPasswordEdit = new QLineEdit(this);
    m_oldPasswordEdit->setEchoMode(QLineEdit::Password);
    m_oldPasswordEdit->setPlaceholderText(QStringLiteral("请输入当前密码"));
    m_oldPasswordEdit->setObjectName(QStringLiteral("oldPasswordEdit"));

    m_newPasswordEdit = new QLineEdit(this);
    m_newPasswordEdit->setEchoMode(QLineEdit::Password);
    m_newPasswordEdit->setPlaceholderText(QStringLiteral("6~32 位，且不能与原密码相同"));
    m_newPasswordEdit->setObjectName(QStringLiteral("newPasswordEdit"));

    m_confirmPasswordEdit = new QLineEdit(this);
    m_confirmPasswordEdit->setEchoMode(QLineEdit::Password);
    m_confirmPasswordEdit->setPlaceholderText(QStringLiteral("请再次输入新密码"));
    m_confirmPasswordEdit->setObjectName(QStringLiteral("confirmPasswordEdit"));

    passwordForm->addRow(QStringLiteral("原密码："), m_oldPasswordEdit);
    passwordForm->addRow(QStringLiteral("新密码："), m_newPasswordEdit);
    passwordForm->addRow(QStringLiteral("确认新密码："), m_confirmPasswordEdit);

    m_changeButton = new QPushButton(QStringLiteral("修改密码"), this);
    m_closeButton = new QPushButton(QStringLiteral("关闭"), this);
    m_changeButton->setMinimumWidth(120);
    m_closeButton->setMinimumWidth(100);
    m_closeButton->setObjectName(QStringLiteral("secondaryButton"));

    auto *buttonBox = new QDialogButtonBox(this);
    buttonBox->addButton(m_changeButton, QDialogButtonBox::AcceptRole);
    buttonBox->addButton(m_closeButton, QDialogButtonBox::RejectRole);

    auto *passwordGroup = new QGroupBox(QStringLiteral("修改密码"), this);
    passwordGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *passwordLayout = new QVBoxLayout(passwordGroup);
    passwordLayout->addLayout(passwordForm);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(DialogChrome::makeHeader(
        this, QStringLiteral("个人中心"),
        QStringLiteral("查看账号资料与读者类型规则；如需修改密码，请填写下方表单。")));
    auto *body = DialogChrome::makeBody(this);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 12);
    bodyLayout->setSpacing(14);
    bodyLayout->addWidget(profileGroup);
    bodyLayout->addWidget(ruleGroup);
    bodyLayout->addWidget(passwordGroup);
    rootLayout->addWidget(body, 1);
    rootLayout->addWidget(DialogChrome::makeFooter(this, buttonBox));

    connect(m_changeButton, &QPushButton::clicked,
            this, &ProfileDialog::changePassword);
    connect(m_closeButton, &QPushButton::clicked,
            this, &QDialog::reject);

    loadProfile();
    loadReaderTypes();
    adjustSize();
}

bool ProfileDialog::passwordChanged() const
{
    return m_passwordChanged;
}

void ProfileDialog::loadProfile()
{
    if (!m_apiClient)
        return;

    QNetworkReply *reply = m_apiClient->get(QStringLiteral("/api/auth/me"));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        handleProfileReply(reply);
    });
}

void ProfileDialog::loadReaderTypes()
{
    if (!m_apiClient)
        return;

    QNetworkReply *reply =
        m_apiClient->get(QStringLiteral("/api/reader-types"));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        handleReaderTypesReply(reply);
    });
}

void ProfileDialog::handleProfileReply(QNetworkReply *reply)
{
    const int status =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    if (status == 401) {
        reject();
        return;
    }

    if (status == 0) {
        m_loadStatusLabel->setText(
            QStringLiteral("资料加载失败：无法连接服务器（%1）").arg(errorText));
        m_loadStatusLabel->setVisible(true);
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response =
        document.isObject() ? document.object() : QJsonObject();
    const QString serverMessage =
        response.value(QStringLiteral("message")).toString();

    if (status != 200 || parseError.error != QJsonParseError::NoError
        || !document.isObject()
        || response.value(QStringLiteral("code")).toInt() != 200
        || !response.value(QStringLiteral("data")).isObject()) {
        m_loadStatusLabel->setText(
            QStringLiteral("资料加载失败：%1")
                .arg(serverMessage.isEmpty()
                         ? QStringLiteral("服务器返回的数据格式不正确")
                         : serverMessage));
        m_loadStatusLabel->setVisible(true);
        return;
    }

    m_user = response.value(QStringLiteral("data")).toObject();
    m_loadStatusLabel->setVisible(false);
    updateProfileLabels();
    updateRulesLabel();
}

void ProfileDialog::handleReaderTypesReply(QNetworkReply *reply)
{
    const int status =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    if (status == 401) {
        reject();
        return;
    }

    if (status == 0) {
        m_rulesFailed = true;
        m_ruleLabel->setText(
            QStringLiteral("借阅规则加载失败：无法连接服务器（%1）").arg(errorText));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response =
        document.isObject() ? document.object() : QJsonObject();
    const QString serverMessage =
        response.value(QStringLiteral("message")).toString();

    if (status != 200 || parseError.error != QJsonParseError::NoError
        || !document.isObject()
        || response.value(QStringLiteral("code")).toInt() != 200
        || !response.value(QStringLiteral("data")).isArray()) {
        m_rulesFailed = true;
        m_ruleLabel->setText(
            QStringLiteral("借阅规则加载失败：%1")
                .arg(serverMessage.isEmpty()
                         ? QStringLiteral("服务器返回的数据格式不正确")
                         : serverMessage));
        return;
    }

    m_readerTypes = response.value(QStringLiteral("data")).toArray();
    m_rulesLoaded = true;
    m_rulesFailed = false;
    updateRulesLabel();
}

void ProfileDialog::changePassword()
{
    if (!m_apiClient)
        return;

    const QString oldPassword = m_oldPasswordEdit->text();
    const QString newPassword = m_newPasswordEdit->text();
    const QString confirmPassword = m_confirmPasswordEdit->text();

    if (oldPassword.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("请输入原密码。"));
        m_oldPasswordEdit->setFocus();
        return;
    }
    if (newPassword.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("请输入新密码。"));
        m_newPasswordEdit->setFocus();
        return;
    }
    if (newPassword.size() < 6 || newPassword.size() > 32) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("新密码长度必须为 6~32 位。"));
        m_newPasswordEdit->setFocus();
        return;
    }
    if (newPassword == oldPassword) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("新密码不能与原密码相同。"));
        m_newPasswordEdit->setFocus();
        return;
    }
    if (newPassword != confirmPassword) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("两次输入的新密码不一致。"));
        m_confirmPasswordEdit->setFocus();
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("old_password"), oldPassword);
    body.insert(QStringLiteral("new_password"), newPassword);

    setPasswordBusy(true);
    QNetworkReply *reply =
        m_apiClient->put(QStringLiteral("/api/auth/password"), body);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        handlePasswordReply(reply);
    });
}

void ProfileDialog::handlePasswordReply(QNetworkReply *reply)
{
    const int status =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const QString errorText = reply->errorString();
    reply->deleteLater();

    setPasswordBusy(false);

    if (status == 401) {
        reject();
        return;
    }

    if (status == 0) {
        QMessageBox::warning(
            this, QStringLiteral("修改密码失败"),
            QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                .arg(errorText));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(payload, &parseError);
    const QJsonObject response =
        document.isObject() ? document.object() : QJsonObject();
    const QString serverMessage =
        response.value(QStringLiteral("message")).toString();

    if (status != 200 || parseError.error != QJsonParseError::NoError
        || !document.isObject()
        || response.value(QStringLiteral("code")).toInt() != 200) {
        QMessageBox::warning(
            this, QStringLiteral("修改密码失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("服务器返回的数据格式不正确")
                : serverMessage);
        return;
    }

    m_passwordChanged = true;
    QMessageBox::information(this, QStringLiteral("修改成功"),
                             QStringLiteral("密码修改成功，请重新登录。"));
    accept();
}

void ProfileDialog::updateProfileLabels()
{
    const QString dash = QStringLiteral("—");
    auto textOrDash = [&dash](const QJsonValue &value) {
        return value.isString() && !value.toString().isEmpty()
                   ? value.toString()
                   : dash;
    };

    m_usernameLabel->setText(textOrDash(m_user.value(QStringLiteral("username"))));
    m_nameLabel->setText(textOrDash(m_user.value(QStringLiteral("real_name"))));
    m_roleLabel->setText(roleText(m_user.value(QStringLiteral("role")).toString()));
    m_typeLabel->setText(
        textOrDash(m_user.value(QStringLiteral("reader_type_name"))));
    m_phoneLabel->setText(textOrDash(m_user.value(QStringLiteral("phone"))));
    m_emailLabel->setText(textOrDash(m_user.value(QStringLiteral("email"))));
    m_statusLabel->setText(
        statusText(m_user.value(QStringLiteral("status")).toString()));

    QString createdAt = m_user.value(QStringLiteral("created_at")).toString();
    createdAt.replace(QLatin1Char('T'), QLatin1Char(' '));
    m_createdLabel->setText(createdAt.isEmpty() ? dash : createdAt);
}

void ProfileDialog::updateRulesLabel()
{
    if (!m_rulesLoaded) {
        if (!m_rulesFailed)
            m_ruleLabel->setText(QStringLiteral("加载中..."));
        return;
    }

    if (m_readerTypes.isEmpty()) {
        m_ruleLabel->setText(QStringLiteral("暂无读者类型规则。"));
        return;
    }

    QStringList allRules;
    for (const QJsonValue &value : m_readerTypes) {
        const QJsonObject rule = value.toObject();
        allRules.append(ruleSummary(rule));
    }

    const QString role = m_user.value(QStringLiteral("role")).toString();
    if (role != QLatin1String("reader")) {
        m_ruleLabel->setText(
            QStringLiteral("管理员账号不使用读者借阅类型。\n\n读者类型规则：\n%1")
                .arg(allRules.join(QLatin1Char('\n'))));
        return;
    }

    const int typeId = m_user.value(QStringLiteral("reader_type_id")).toInt();
    const QString typeCode =
        m_user.value(QStringLiteral("reader_type_code")).toString();
    QJsonObject currentRule;
    for (const QJsonValue &value : m_readerTypes) {
        const QJsonObject rule = value.toObject();
        if ((typeId > 0
             && rule.value(QStringLiteral("reader_type_id")).toInt() == typeId)
            || (!typeCode.isEmpty()
                && rule.value(QStringLiteral("type_code")).toString()
                       == typeCode)) {
            currentRule = rule;
            break;
        }
    }

    if (currentRule.isEmpty()) {
        m_ruleLabel->setText(
            QStringLiteral("未找到当前读者类型的借阅规则。\n\n全部类型：\n%1")
                .arg(allRules.join(QLatin1Char('\n'))));
        return;
    }

    m_ruleLabel->setText(
        QStringLiteral("当前读者类型：%1\n"
                       "可借上限：%2 本\n"
                       "借阅期限：%3 天\n"
                       "续借上限：%4 次")
            .arg(currentRule.value(QStringLiteral("type_name")).toString(),
                 QString::number(
                     currentRule.value(QStringLiteral("max_borrow_count")).toInt()),
                 QString::number(
                     currentRule.value(QStringLiteral("loan_days")).toInt()),
                 QString::number(
                     currentRule.value(QStringLiteral("max_renew_count")).toInt())));
}

void ProfileDialog::setPasswordBusy(bool busy)
{
    m_changeButton->setEnabled(!busy);
    m_changeButton->setText(busy ? QStringLiteral("修改中...")
                                 : QStringLiteral("修改密码"));
    if (m_closeButton)
        m_closeButton->setEnabled(!busy);
}
