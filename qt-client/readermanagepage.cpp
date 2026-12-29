#include "readermanagepage.h"
#include "apiclient.h"
#include "dialogchrome.h"
#include "readeditdialog.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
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
#include <QPushButton>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>
#include "statustagdelegate.h"
#include "emptytablehelper.h"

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
        result.error = QStringLiteral("无法连接服务器，请确认后端已启动。\n%1")
                           .arg(networkError);
        return result;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(payload,
                                                           &parseError);
    const bool validObject =
        parseError.error == QJsonParseError::NoError && document.isObject();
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

QString optionalText(const QJsonValue &value)
{
    if (value.isNull() || value.isUndefined())
        return QStringLiteral("—");
    const QString text = value.toString().trimmed();
    return text.isEmpty() ? QStringLiteral("—") : text;
}

QString readerTypeName(const QJsonObject &reader, const QJsonArray &types)
{
    QString name =
        reader.value(QStringLiteral("reader_type_name")).toString().trimmed();
    if (!name.isEmpty())
        return name;

    const int typeId =
        reader.value(QStringLiteral("reader_type_id")).toInt();
    for (const QJsonValue &value : types) {
        const QJsonObject type = value.toObject();
        if (type.value(QStringLiteral("reader_type_id")).toInt() == typeId) {
            name = type.value(QStringLiteral("type_name")).toString();
            if (!name.isEmpty())
                return name;
        }
    }
    return QStringLiteral("—");
}

bool promptResetPassword(QWidget *parent,
                         const QString &readerName,
                         const QString &username,
                         QString &newPassword)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("重置密码"));
    dialog.setModal(true);
    dialog.setMinimumWidth(500);

    auto *infoLabel = new QLabel(
        QStringLiteral("读者：%1（%2）").arg(readerName, username), &dialog);
    infoLabel->setObjectName(QStringLiteral("dialogInfo"));

    auto *passwordEdit = new QLineEdit(&dialog);
    passwordEdit->setObjectName(QStringLiteral("resetPasswordEdit"));
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setMaxLength(32);
    passwordEdit->setPlaceholderText(QStringLiteral("请输入 6~32 位新密码"));

    auto *confirmEdit = new QLineEdit(&dialog);
    confirmEdit->setObjectName(QStringLiteral("resetConfirmPasswordEdit"));
    confirmEdit->setEchoMode(QLineEdit::Password);
    confirmEdit->setMaxLength(32);
    confirmEdit->setPlaceholderText(QStringLiteral("请再次输入新密码"));

    auto *formLayout = new QFormLayout;
    formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    formLayout->addRow(QStringLiteral("新密码 *"), passwordEdit);
    formLayout->addRow(QStringLiteral("确认新密码 *"), confirmEdit);

    auto *formGroup = new QGroupBox(QStringLiteral("新密码"), &dialog);
    formGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *formGroupLayout = new QVBoxLayout(formGroup);
    formGroupLayout->addLayout(formLayout);

    auto *buttonBox = new QDialogButtonBox(&dialog);
    auto *okButton = new QPushButton(QStringLiteral("确认重置"), &dialog);
    okButton->setDefault(true);
    auto *cancelButton = new QPushButton(QStringLiteral("取消"), &dialog);
    cancelButton->setObjectName(QStringLiteral("secondaryButton"));
    buttonBox->addButton(okButton, QDialogButtonBox::AcceptRole);
    buttonBox->addButton(cancelButton, QDialogButtonBox::RejectRole);

    QObject::connect(buttonBox, &QDialogButtonBox::accepted,
                     &dialog, [&]() {
        const QString password = passwordEdit->text();
        if (password.size() < 6 || password.size() > 32) {
            QMessageBox::warning(&dialog, QStringLiteral("输入有误"),
                                 QStringLiteral("新密码长度必须为 6~32 位。"));
            passwordEdit->setFocus();
            return;
        }
        if (password != confirmEdit->text()) {
            QMessageBox::warning(&dialog, QStringLiteral("输入有误"),
                                 QStringLiteral("两次输入的密码不一致。"));
            confirmEdit->setFocus();
            return;
        }
        newPassword = password;
        dialog.accept();
    });
    QObject::connect(buttonBox, &QDialogButtonBox::rejected,
                     &dialog, &QDialog::reject);

    auto *rootLayout = new QVBoxLayout(&dialog);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(DialogChrome::makeHeader(
        &dialog, QStringLiteral("重置密码"),
        QStringLiteral("为读者设置新的登录密码，长度为 6~32 位。")));
    auto *body = DialogChrome::makeBody(&dialog);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 12);
    bodyLayout->setSpacing(14);
    bodyLayout->addWidget(infoLabel);
    bodyLayout->addWidget(formGroup);
    bodyLayout->addStretch();
    rootLayout->addWidget(body, 1);
    rootLayout->addWidget(DialogChrome::makeFooter(&dialog, buttonBox));

    return dialog.exec() == QDialog::Accepted;
}

} // namespace

ReaderManagePage::ReaderManagePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_keywordEdit(new QLineEdit(this))
    , m_typeCombo(new QComboBox(this))
    , m_statusCombo(new QComboBox(this))
    , m_table(new QTableWidget(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 位读者"), this))
    , m_prevButton(new QPushButton(QStringLiteral("上一页"), this))
    , m_nextButton(new QPushButton(QStringLiteral("下一页"), this))
    , m_pageLabel(new QLabel(QStringLiteral("第 1 / 1 页"), this))
    , m_currentPage(1)
    , m_pageSize(10)
    , m_total(0)
    , m_totalPages(0)
{
    auto *titleLabel = new QLabel(QStringLiteral("读者管理"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *hintLabel = new QLabel(
        QStringLiteral("管理读者账号、读者类型与账号状态。"), this);
    hintLabel->setStyleSheet(QStringLiteral("color: #555555;"));

    auto *refreshButton = new QPushButton(QStringLiteral("刷新"), this);
    refreshButton->setObjectName(QStringLiteral("readerRefreshButton"));
    refreshButton->setMinimumWidth(80);
    auto *addButton = new QPushButton(QStringLiteral("新增读者"), this);
    addButton->setObjectName(QStringLiteral("readerAddButton"));
    addButton->setMinimumWidth(110);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addSpacing(16);
    titleLayout->addWidget(hintLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(refreshButton);
    titleLayout->addWidget(addButton);

    m_keywordEdit->setObjectName(QStringLiteral("readerKeywordEdit"));
    m_keywordEdit->setPlaceholderText(
        QStringLiteral("搜索登录账号或真实姓名"));
    m_keywordEdit->setClearButtonEnabled(true);
    m_keywordEdit->setMinimumWidth(260);

    m_typeCombo->setObjectName(QStringLiteral("readerTypeFilterCombo"));
    m_typeCombo->addItem(QStringLiteral("全部类型"), 0);
    m_typeCombo->setMinimumWidth(140);

    m_statusCombo->setObjectName(QStringLiteral("readerStatusFilterCombo"));
    m_statusCombo->addItem(QStringLiteral("全部状态"), QString());
    m_statusCombo->addItem(QStringLiteral("正常"), QStringLiteral("active"));
    m_statusCombo->addItem(QStringLiteral("已停用"),
                           QStringLiteral("disabled"));
    m_statusCombo->setMinimumWidth(120);

    auto *searchButton = new QPushButton(QStringLiteral("搜索"), this);
    searchButton->setObjectName(QStringLiteral("readerSearchButton"));
    auto *resetButton = new QPushButton(QStringLiteral("重置"), this);
    resetButton->setObjectName(QStringLiteral("readerResetButton"));

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(m_keywordEdit, 1);
    filterLayout->addWidget(m_typeCombo);
    filterLayout->addWidget(m_statusCombo);
    filterLayout->addWidget(searchButton);
    filterLayout->addWidget(resetButton);

    m_table->setObjectName(QStringLiteral("readerTable"));
    m_table->setColumnCount(8);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("账号"),
        QStringLiteral("真实姓名"),
        QStringLiteral("读者类型"),
        QStringLiteral("手机号"),
        QStringLiteral("邮箱"),
        QStringLiteral("状态"),
        QStringLiteral("注册时间"),
        QStringLiteral("操作"),
    });
    m_table->setItemDelegateForColumn(5, new StatusTagDelegate(m_table));
    new EmptyTableHelper(m_table,
                         QStringLiteral("没有找到符合条件的读者"),
                         QStringLiteral("调整关键词、读者类型或状态筛选"));
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(
        7, QHeaderView::Fixed);
    m_table->setColumnWidth(7, 250);
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        "}"));

    m_summaryLabel->setObjectName(QStringLiteral("readerSummaryLabel"));
    m_prevButton->setObjectName(QStringLiteral("readerPrevButton"));
    m_nextButton->setObjectName(QStringLiteral("readerNextButton"));
    m_pageLabel->setObjectName(QStringLiteral("readerPageLabel"));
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
    rootLayout->addWidget(m_table, 1);
    rootLayout->addLayout(pagerLayout);

    connect(refreshButton, &QPushButton::clicked,
            this, &ReaderManagePage::refresh);
    connect(addButton, &QPushButton::clicked,
            this, &ReaderManagePage::openAddReader);
    connect(searchButton, &QPushButton::clicked,
            this, [this]() {
        loadReaders(1);
    });
    connect(m_keywordEdit, &QLineEdit::returnPressed,
            this, [this]() {
        loadReaders(1);
    });
    connect(resetButton, &QPushButton::clicked,
            this, [this]() {
        m_keywordEdit->clear();
        m_typeCombo->setCurrentIndex(0);
        m_statusCombo->setCurrentIndex(0);
        loadReaders(1);
    });
    connect(m_prevButton, &QPushButton::clicked,
            this, [this]() {
        if (m_currentPage > 1)
            loadReaders(m_currentPage - 1);
    });
    connect(m_nextButton, &QPushButton::clicked,
            this, [this]() {
        if (m_currentPage < m_totalPages)
            loadReaders(m_currentPage + 1);
    });

    refresh();
}

void ReaderManagePage::refresh()
{
    if (m_currentPage < 1)
        m_currentPage = 1;
    loadReaderTypes();
    loadReaders(m_currentPage);
}

void ReaderManagePage::loadReaderTypes()
{
    if (!m_apiClient)
        return;
    QNetworkReply *reply =
        m_apiClient->get(QStringLiteral("/api/reader-types"));
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleReaderTypesReply(reply);
    });
}

void ReaderManagePage::handleReaderTypesReply(QNetworkReply *reply)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();

    if (result.status == 401 || !result.ok)
        return;

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    QJsonArray types;
    if (dataValue.isArray()) {
        types = dataValue.toArray();
    } else if (dataValue.isObject()
               && dataValue.toObject().value(QStringLiteral("items")).isArray()) {
        types = dataValue.toObject().value(QStringLiteral("items")).toArray();
    } else {
        return;
    }

    m_readerTypes = types;
    const int previousTypeId = m_typeCombo->currentData().toInt();
    m_typeCombo->blockSignals(true);
    m_typeCombo->clear();
    m_typeCombo->addItem(QStringLiteral("全部类型"), 0);
    for (const QJsonValue &value : m_readerTypes) {
        const QJsonObject type = value.toObject();
        const int typeId =
            type.value(QStringLiteral("reader_type_id")).toInt();
        const QString typeName =
            type.value(QStringLiteral("type_name")).toString();
        if (typeId > 0 && !typeName.isEmpty())
            m_typeCombo->addItem(typeName, typeId);
    }
    int typeIndex = 0;
    if (previousTypeId > 0) {
        const int found = m_typeCombo->findData(previousTypeId);
        if (found >= 0)
            typeIndex = found;
    }
    m_typeCombo->setCurrentIndex(typeIndex);
    m_typeCombo->blockSignals(false);
}

void ReaderManagePage::loadReaders(int page)
{
    if (!m_apiClient)
        return;
    if (page < 1)
        page = 1;
    m_currentPage = page;

    if (m_prevButton)
        m_prevButton->setEnabled(false);
    if (m_nextButton)
        m_nextButton->setEnabled(false);
    if (m_summaryLabel)
        m_summaryLabel->setText(QStringLiteral("正在加载读者..."));

    QStringList parameters;
    parameters << QStringLiteral("page=%1").arg(m_currentPage)
               << QStringLiteral("page_size=%1").arg(m_pageSize);

    const QString keyword = m_keywordEdit->text().trimmed();
    if (!keyword.isEmpty()) {
        parameters << QStringLiteral("keyword=%1")
                          .arg(QString::fromLatin1(
                              QUrl::toPercentEncoding(keyword)));
    }
    const int typeId = m_typeCombo->currentData().toInt();
    if (typeId > 0)
        parameters << QStringLiteral("reader_type_id=%1").arg(typeId);
    const QString status = m_statusCombo->currentData().toString();
    if (!status.isEmpty())
        parameters << QStringLiteral("status=%1").arg(status);

    const QString path = QStringLiteral("/api/users/readers?%1")
                             .arg(parameters.join(QLatin1Char('&')));
    QNetworkReply *reply = m_apiClient->get(path);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleReadersReply(reply);
    });
}

void ReaderManagePage::handleReadersReply(QNetworkReply *reply)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();

    if (result.status == 401)
        return;

    if (!result.ok) {
        m_summaryLabel->setText(QStringLiteral("加载读者失败"));
        updatePaging();
        QMessageBox::warning(this, QStringLiteral("加载失败"), result.error);
        return;
    }

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    if (!dataValue.isObject()) {
        m_summaryLabel->setText(QStringLiteral("加载读者失败"));
        updatePaging();
        QMessageBox::warning(this, QStringLiteral("加载失败"),
                             QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    const QJsonObject data = dataValue.toObject();
    const QJsonArray items = data.value(QStringLiteral("items")).toArray();
    const int total = data.value(QStringLiteral("total")).toInt();
    const int returnedPage = data.value(QStringLiteral("page")).toInt();
    int totalPages = data.value(QStringLiteral("total_pages")).toInt();
    const int pageSize = data.value(QStringLiteral("page_size")).toInt(10);
    if (totalPages <= 0 && total > 0)
        totalPages = (total + qMax(1, pageSize) - 1) / qMax(1, pageSize);

    if (m_currentPage > totalPages && totalPages >= 1) {
        loadReaders(totalPages);
        return;
    }

    m_total = total;
    m_totalPages = totalPages;
    if (returnedPage > 0)
        m_currentPage = returnedPage;
    fillTable(items);
    m_summaryLabel->setText(
        QStringLiteral("共 %1 位读者").arg(m_total));
    updatePaging();
}

void ReaderManagePage::fillTable(const QJsonArray &readers)
{
    m_table->setRowCount(0);
    m_table->setRowCount(readers.size());

    for (int row = 0; row < readers.size(); ++row) {
        const QJsonObject reader = readers.at(row).toObject();
        const int readerId =
            reader.value(QStringLiteral("user_id")).toInt();
        const QString username =
            reader.value(QStringLiteral("username")).toString();
        const QString realName =
            reader.value(QStringLiteral("real_name")).toString();
        const QString status =
            reader.value(QStringLiteral("status")).toString();
        const bool isActive = status == QLatin1String("active");

        auto *accountItem = new QTableWidgetItem(
            username.isEmpty() ? QStringLiteral("—") : username);
        accountItem->setData(Qt::UserRole, readerId);
        m_table->setItem(row, 0, accountItem);

        m_table->setItem(
            row, 1,
            new QTableWidgetItem(realName.isEmpty() ? QStringLiteral("—")
                                                    : realName));
        m_table->setItem(
            row, 2,
            new QTableWidgetItem(readerTypeName(reader, m_readerTypes)));

        const QJsonValue phoneValue = reader.value(QStringLiteral("phone"));
        auto *phoneItem = new QTableWidgetItem(optionalText(phoneValue));
        phoneItem->setToolTip(optionalText(phoneValue));
        m_table->setItem(row, 3, phoneItem);

        const QJsonValue emailValue = reader.value(QStringLiteral("email"));
        auto *emailItem = new QTableWidgetItem(optionalText(emailValue));
        emailItem->setToolTip(optionalText(emailValue));
        m_table->setItem(row, 4, emailItem);

        auto *statusItem = new QTableWidgetItem(
            isActive ? QStringLiteral("正常") : QStringLiteral("已停用"));
        statusItem->setForeground(
            QBrush(QColor(isActive ? QStringLiteral("#1E8449")
                                   : QStringLiteral("#C0392B"))));
        m_table->setItem(row, 5, statusItem);

        const QJsonValue createdValue =
            reader.value(QStringLiteral("created_at"));
        m_table->setItem(row, 6,
                         new QTableWidgetItem(optionalText(createdValue)));

        auto *opsWidget = new QWidget(m_table);
        auto *opsLayout = new QHBoxLayout(opsWidget);
        opsLayout->setContentsMargins(4, 3, 4, 3);
        opsLayout->setSpacing(4);

        auto *editButton =
            new QPushButton(QStringLiteral("编辑"), opsWidget);
        editButton->setObjectName(
            QStringLiteral("readerEditButton_%1").arg(readerId));
        editButton->setMinimumWidth(52);
        auto *statusButton = new QPushButton(
            isActive ? QStringLiteral("停用") : QStringLiteral("启用"),
            opsWidget);
        statusButton->setObjectName(
            QStringLiteral("readerStatusButton_%1").arg(readerId));
        statusButton->setMinimumWidth(52);
        auto *resetButton =
            new QPushButton(QStringLiteral("重置密码"), opsWidget);
        resetButton->setObjectName(
            QStringLiteral("readerResetButton_%1").arg(readerId));
        resetButton->setMinimumWidth(78);

        opsLayout->addStretch();
        opsLayout->addWidget(editButton);
        opsLayout->addWidget(statusButton);
        opsLayout->addWidget(resetButton);
        opsLayout->addStretch();
        m_table->setCellWidget(row, 7, opsWidget);

        QPointer<QPushButton> editPointer(editButton);
        connect(editButton, &QPushButton::clicked,
                this, [this, readerId, editPointer]() {
            editReader(readerId, editPointer);
        });

        QPointer<QPushButton> statusPointer(statusButton);
        connect(statusButton, &QPushButton::clicked,
                this, [this, readerId, realName, status, statusPointer]() {
            toggleReaderStatus(readerId, realName, status, statusPointer);
        });

        QPointer<QPushButton> resetPointer(resetButton);
        connect(resetButton, &QPushButton::clicked,
                this, [this, readerId, realName, username, resetPointer]() {
            resetPassword(readerId, realName, username, resetPointer);
        });
    }
}

void ReaderManagePage::updatePaging()
{
    if (m_prevButton)
        m_prevButton->setEnabled(m_currentPage > 1);
    if (m_nextButton)
        m_nextButton->setEnabled(m_totalPages > 0
                                 && m_currentPage < m_totalPages);
    if (m_pageLabel) {
        if (m_totalPages <= 0) {
            m_pageLabel->setText(QStringLiteral("第 1 / 1 页"));
        } else {
            m_pageLabel->setText(QStringLiteral("第 %1 / %2 页")
                                     .arg(m_currentPage)
                                     .arg(m_totalPages));
        }
    }
}

void ReaderManagePage::openAddReader()
{
    if (!m_apiClient)
        return;
    if (m_readerTypes.isEmpty()) {
        loadReaderTypes();
        QMessageBox::warning(
            this, QStringLiteral("无法新增读者"),
            QStringLiteral("读者类型列表尚未加载，请稍后重试。"));
        return;
    }

    ReaderEditDialog dialog(m_apiClient, m_readerTypes,
                            QJsonObject(), this);
    if (dialog.exec() == QDialog::Accepted)
        refresh();
}

void ReaderManagePage::editReader(int readerId,
                                  QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;
    if (m_readerTypes.isEmpty()) {
        loadReaderTypes();
        QMessageBox::warning(
            this, QStringLiteral("无法编辑读者"),
            QStringLiteral("读者类型列表尚未加载，请稍后重试。"));
        return;
    }

    if (button) {
        button->setEnabled(false);
        button->setText(QStringLiteral("加载中..."));
    }

    QNetworkReply *reply = m_apiClient->get(
        QStringLiteral("/api/users/readers/%1").arg(readerId));
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, button]() {
        handleReaderDetailReply(reply, button);
    });
}

void ReaderManagePage::handleReaderDetailReply(
    QNetworkReply *reply, QPointer<QPushButton> button)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();

    auto restore = [button]() {
        if (button) {
            button->setEnabled(true);
            button->setText(QStringLiteral("编辑"));
        }
    };

    if (result.status == 401) {
        restore();
        return;
    }

    if (!result.ok) {
        restore();
        QMessageBox::warning(this, QStringLiteral("加载失败"), result.error);
        return;
    }

    const QJsonValue dataValue = result.root.value(QStringLiteral("data"));
    if (!dataValue.isObject()) {
        restore();
        QMessageBox::warning(this, QStringLiteral("加载失败"),
                             QStringLiteral("服务器返回的数据格式不正确。"));
        return;
    }

    restore();
    const QJsonObject reader = dataValue.toObject();
    ReaderEditDialog dialog(m_apiClient, m_readerTypes, reader, this);
    if (dialog.exec() == QDialog::Accepted)
        refresh();
}

void ReaderManagePage::toggleReaderStatus(
    int readerId,
    const QString &name,
    const QString &currentStatus,
    QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;

    const bool isActive = currentStatus == QLatin1String("active");
    const QString targetStatus =
        isActive ? QStringLiteral("disabled") : QStringLiteral("active");

    if (isActive) {
        QMessageBox confirm(
            QMessageBox::Question, QStringLiteral("确认停用"),
            QStringLiteral("确定要停用读者「%1」吗？\n"
                           "停用后该读者将无法登录和借阅图书。")
                .arg(name),
            QMessageBox::NoButton, this);
        confirm.setTextFormat(Qt::PlainText);
        QPushButton *disableButton = confirm.addButton(
            QStringLiteral("停用"), QMessageBox::DestructiveRole);
        confirm.addButton(QStringLiteral("取消"),
                          QMessageBox::RejectRole);
        confirm.setDefaultButton(disableButton);
        confirm.exec();
        if (confirm.clickedButton() != disableButton)
            return;
    }

    const QString originalText =
        isActive ? QStringLiteral("停用") : QStringLiteral("启用");
    if (button) {
        button->setEnabled(false);
        button->setText(QStringLiteral("处理中..."));
    }

    QNetworkReply *reply = m_apiClient->put(
        QStringLiteral("/api/users/readers/%1/status").arg(readerId),
        QJsonObject{{QStringLiteral("status"), targetStatus}});
    const QString successText =
        isActive
            ? QStringLiteral("已停用读者「%1」，该读者将无法登录和借阅图书。")
                  .arg(name)
            : QStringLiteral("已启用读者「%1」。").arg(name);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, successText, button, originalText]() {
        handleStatusReply(reply, successText, button, originalText);
    });
}

void ReaderManagePage::handleStatusReply(
    QNetworkReply *reply,
    const QString &successText,
    QPointer<QPushButton> button,
    const QString &originalText)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();

    auto restore = [button, &originalText]() {
        if (button) {
            button->setEnabled(true);
            button->setText(originalText);
        }
    };

    if (result.status == 401) {
        restore();
        return;
    }

    if (!result.ok) {
        restore();
        QMessageBox::warning(this, QStringLiteral("操作失败"), result.error);
        return;
    }

    if (button) {
        button->setEnabled(true);
        button->setText(originalText);
    }
    QMessageBox::information(this, QStringLiteral("操作成功"), successText);
    loadReaders(m_currentPage);
}

void ReaderManagePage::resetPassword(int readerId,
                                     const QString &name,
                                     const QString &username,
                                     QPointer<QPushButton> button)
{
    if (!m_apiClient)
        return;

    QString newPassword;
    if (!promptResetPassword(this, name, username, newPassword))
        return;

    if (button) {
        button->setEnabled(false);
        button->setText(QStringLiteral("重置中..."));
    }

    QNetworkReply *reply = m_apiClient->put(
        QStringLiteral("/api/users/readers/%1/reset-password").arg(readerId),
        QJsonObject{{QStringLiteral("new_password"), newPassword}});
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, name, newPassword, button]() {
        handleResetReply(reply, name, newPassword, button);
    });
}

void ReaderManagePage::handleResetReply(
    QNetworkReply *reply,
    const QString &readerName,
    const QString &newPassword,
    QPointer<QPushButton> button)
{
    const ApiReply result = parseApiReply(reply);
    reply->deleteLater();

    auto restore = [button]() {
        if (button) {
            button->setEnabled(true);
            button->setText(QStringLiteral("重置密码"));
        }
    };

    if (result.status == 401) {
        restore();
        return;
    }

    if (!result.ok) {
        restore();
        QMessageBox::warning(this, QStringLiteral("重置失败"), result.error);
        return;
    }

    restore();
    QMessageBox::information(
        this, QStringLiteral("重置成功"),
        QStringLiteral("读者「%1」的密码已重置。\n\n新密码：%2\n\n"
                       "请将新密码告知读者。")
            .arg(readerName, newPassword));
}
