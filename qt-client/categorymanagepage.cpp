#include "categorymanagepage.h"
#include "apiclient.h"
#include "dialogchrome.h"
#include "emptytablehelper.h"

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
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>

namespace {

void showPlainMessage(QWidget *parent, QMessageBox::Icon icon,
                      const QString &title, const QString &text)
{
    QMessageBox box(icon, title, text, QMessageBox::Ok, parent);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

bool promptCategory(QWidget *parent, const QString &dialogTitle,
                    QString &name, QString &description)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(dialogTitle);
    dialog.resize(480, 360);

    auto *nameEdit = new QLineEdit(name, &dialog);
    nameEdit->setObjectName(QStringLiteral("categoryNameEdit"));
    nameEdit->setPlaceholderText(QStringLiteral("请输入分类名称（最多 50 字）"));
    nameEdit->setMaxLength(50);

    auto *descriptionEdit = new QTextEdit(&dialog);
    descriptionEdit->setObjectName(QStringLiteral("categoryDescriptionEdit"));
    descriptionEdit->setAcceptRichText(false);
    descriptionEdit->setPlaceholderText(QStringLiteral("可选，最多 255 字"));
    descriptionEdit->setPlainText(description);
    descriptionEdit->setFixedHeight(120);

    auto *formLayout = new QFormLayout;
    formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout->addRow(QStringLiteral("分类名称 *"), nameEdit);
    formLayout->addRow(QStringLiteral("分类描述"), descriptionEdit);

    auto *formGroup = new QGroupBox(QStringLiteral("分类信息"), &dialog);
    formGroup->setObjectName(QStringLiteral("dialogGroup"));
    auto *formGroupLayout = new QVBoxLayout(formGroup);
    formGroupLayout->addLayout(formLayout);

    auto *buttonBox = new QDialogButtonBox(&dialog);
    auto *saveButton = new QPushButton(QStringLiteral("保存"), &dialog);
    saveButton->setDefault(true);
    auto *cancelButton = new QPushButton(QStringLiteral("取消"), &dialog);
    cancelButton->setObjectName(QStringLiteral("secondaryButton"));
    buttonBox->addButton(saveButton, QDialogButtonBox::AcceptRole);
    buttonBox->addButton(cancelButton, QDialogButtonBox::RejectRole);

    auto *rootLayout = new QVBoxLayout(&dialog);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    rootLayout->addWidget(DialogChrome::makeHeader(
        &dialog, dialogTitle,
        QStringLiteral("分类名称用于图书归类；描述可选。")));
    auto *body = DialogChrome::makeBody(&dialog);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 12);
    bodyLayout->setSpacing(0);
    bodyLayout->addWidget(formGroup);
    bodyLayout->addStretch();
    rootLayout->addWidget(body, 1);
    rootLayout->addWidget(DialogChrome::makeFooter(&dialog, buttonBox));

    QObject::connect(buttonBox, &QDialogButtonBox::accepted, &dialog,
                     [&dialog, nameEdit, descriptionEdit]() {
        const QString trimmedName = nameEdit->text().trimmed();
        const QString trimmedDescription =
            descriptionEdit->toPlainText().trimmed();

        if (trimmedName.isEmpty()) {
            QMessageBox::warning(&dialog, QStringLiteral("输入有误"),
                                 QStringLiteral("分类名称不能为空。"));
            nameEdit->setFocus();
            return;
        }
        if (trimmedName.size() > 50) {
            QMessageBox::warning(&dialog, QStringLiteral("输入有误"),
                                 QStringLiteral("分类名称最多 50 个字符。"));
            nameEdit->setFocus();
            return;
        }
        if (trimmedDescription.size() > 255) {
            QMessageBox::warning(&dialog, QStringLiteral("输入有误"),
                                 QStringLiteral("分类描述最多 255 个字符。"));
            descriptionEdit->setFocus();
            return;
        }
        dialog.accept();
    });
    QObject::connect(buttonBox, &QDialogButtonBox::rejected,
                     &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return false;

    name = nameEdit->text().trimmed();
    description = descriptionEdit->toPlainText().trimmed();
    return true;
}

} // namespace

CategoryManagePage::CategoryManagePage(ApiClient *apiClient, QWidget *parent)
    : QWidget(parent)
    , m_apiClient(apiClient)
    , m_addButton(new QPushButton(QStringLiteral("新增分类"), this))
    , m_refreshButton(new QPushButton(QStringLiteral("刷新"), this))
    , m_table(new QTableWidget(this))
    , m_summaryLabel(new QLabel(QStringLiteral("共 0 个分类"), this))
{
    auto *titleLabel = new QLabel(QStringLiteral("分类管理"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto *hintLabel = new QLabel(
        QStringLiteral("分类用于图书归类；仍有图书的分类不能删除。"), this);
    hintLabel->setStyleSheet(QStringLiteral("color: #555555;"));

    m_addButton->setMinimumWidth(110);
    m_refreshButton->setMinimumWidth(80);

    auto *titleLayout = new QHBoxLayout;
    titleLayout->addWidget(titleLabel);
    titleLayout->addSpacing(16);
    titleLayout->addWidget(hintLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_refreshButton);
    titleLayout->addWidget(m_addButton);

    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("ID"),
        QStringLiteral("分类名称"),
        QStringLiteral("分类描述"),
        QStringLiteral("操作"),
    });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Fixed);
    m_table->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 80);
    m_table->setColumnWidth(3, 180);
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget::item:selected {"
        " background-color: #D6EAF8;"
        " color: #17202A;"
        "}"));
    new EmptyTableHelper(m_table,
                         QStringLiteral("暂无分类"),
                         QStringLiteral("点击右上角“新增分类”创建第一个分类"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(12);
    rootLayout->addLayout(titleLayout);
    rootLayout->addWidget(m_table, 1);
    rootLayout->addWidget(m_summaryLabel);

    connect(m_addButton, &QPushButton::clicked,
            this, &CategoryManagePage::addCategory);
    connect(m_refreshButton, &QPushButton::clicked,
            this, &CategoryManagePage::refresh);

    refresh();
}

void CategoryManagePage::refresh()
{
    if (!m_apiClient)
        return;

    m_summaryLabel->setText(QStringLiteral("加载中..."));
    QNetworkReply *reply = m_apiClient->get(QStringLiteral("/api/categories"));
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleCategoriesReply(reply);
    });
}

void CategoryManagePage::handleCategoriesReply(QNetworkReply *reply)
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
            this, QMessageBox::Warning, QStringLiteral("加载分类失败"),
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
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning, QStringLiteral("加载分类失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    const QJsonValue dataValue = response.value(QStringLiteral("data"));
    if (!dataValue.isArray()) {
        m_summaryLabel->setText(QStringLiteral("加载失败"));
        showPlainMessage(
            this, QMessageBox::Warning, QStringLiteral("加载分类失败"),
            QStringLiteral("服务器返回的分类数据格式不正确。"));
        return;
    }

    fillTable(dataValue.toArray());
}

void CategoryManagePage::fillTable(const QJsonArray &items)
{
    m_table->clearContents();
    m_table->setRowCount(static_cast<int>(items.size()));

    for (int row = 0; row < items.size(); ++row) {
        const QJsonObject category = items.at(row).toObject();
        const int categoryId =
            category.value(QStringLiteral("category_id")).toInt();
        const QString name =
            category.value(QStringLiteral("category_name")).toString();
        const QString description =
            category.value(QStringLiteral("description")).toString();
        const QString displayDescription = description.isEmpty()
                                               ? QStringLiteral("—")
                                               : description.simplified();

        auto *idItem = new QTableWidgetItem(QString::number(categoryId));
        idItem->setData(Qt::UserRole, categoryId);
        idItem->setTextAlignment(Qt::AlignCenter);

        auto *nameItem = new QTableWidgetItem(name);
        auto *descriptionItem = new QTableWidgetItem(displayDescription);
        descriptionItem->setToolTip(description);

        m_table->setItem(row, 0, idItem);
        m_table->setItem(row, 1, nameItem);
        m_table->setItem(row, 2, descriptionItem);

        auto *actionWidget = new QWidget(m_table);
        auto *actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(6, 3, 6, 3);
        actionLayout->setSpacing(6);

        auto *editButton = new QPushButton(QStringLiteral("编辑"), actionWidget);
        auto *deleteButton = new QPushButton(QStringLiteral("删除"), actionWidget);
        editButton->setMinimumWidth(64);
        deleteButton->setMinimumWidth(64);
        actionLayout->addWidget(editButton);
        actionLayout->addWidget(deleteButton);
        actionLayout->addStretch();
        m_table->setCellWidget(row, 3, actionWidget);

        connect(editButton, &QPushButton::clicked,
                this, [this, categoryId, name, description]() {
            editCategory(categoryId, name, description);
        });
        connect(deleteButton, &QPushButton::clicked,
                this, [this, categoryId, name]() {
            deleteCategory(categoryId, name);
        });
    }

    m_summaryLabel->setText(
        QStringLiteral("共 %1 个分类").arg(items.size()));
}

void CategoryManagePage::addCategory()
{
    if (!m_apiClient)
        return;

    QString name;
    QString description;
    if (!promptCategory(this, QStringLiteral("新增分类"), name, description))
        return;

    QJsonObject body;
    body.insert(QStringLiteral("category_name"), name);
    if (!description.isEmpty())
        body.insert(QStringLiteral("description"), description);

    QNetworkReply *reply = m_apiClient->post(
        QStringLiteral("/api/categories"), body);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, name]() {
        handleMutationReply(
            reply, QStringLiteral("新增分类"),
            QStringLiteral("分类「%1」已添加。").arg(name));
    });
}

void CategoryManagePage::editCategory(int categoryId, const QString &name,
                                      const QString &description)
{
    if (!m_apiClient)
        return;

    QString newName = name;
    QString newDescription = description;
    if (!promptCategory(this, QStringLiteral("编辑分类"),
                        newName, newDescription))
        return;

    QJsonObject body;
    body.insert(QStringLiteral("category_name"), newName);
    body.insert(QStringLiteral("description"), newDescription);

    QNetworkReply *reply = m_apiClient->put(
        QStringLiteral("/api/categories/%1").arg(categoryId), body);
    connect(reply, &QNetworkReply::finished,
            this, [this, reply]() {
        handleMutationReply(
            reply, QStringLiteral("编辑分类"),
            QStringLiteral("分类信息已保存。"));
    });
}

void CategoryManagePage::deleteCategory(int categoryId, const QString &name)
{
    if (!m_apiClient)
        return;

    QMessageBox confirm(QMessageBox::Question, QStringLiteral("确认删除"),
                        QStringLiteral("确定要删除分类「%1」吗？\n"
                                       "如果该分类下仍有图书，后端会拒绝删除。")
                            .arg(name),
                        QMessageBox::NoButton, this);
    confirm.setTextFormat(Qt::PlainText);
    QPushButton *deleteButton = confirm.addButton(
        QStringLiteral("删除"), QMessageBox::DestructiveRole);
    confirm.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    confirm.setDefaultButton(deleteButton);
    confirm.exec();
    if (confirm.clickedButton() != deleteButton)
        return;

    QNetworkReply *reply = m_apiClient->del(
        QStringLiteral("/api/categories/%1").arg(categoryId));
    connect(reply, &QNetworkReply::finished,
            this, [this, reply, name]() {
        handleMutationReply(
            reply, QStringLiteral("删除分类"),
            QStringLiteral("分类「%1」已删除。").arg(name));
    });
}

void CategoryManagePage::handleMutationReply(QNetworkReply *reply,
                                             const QString &successTitle,
                                             const QString &successMessage)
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
        showPlainMessage(
            this, QMessageBox::Warning, successTitle + QStringLiteral("失败"),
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
        showPlainMessage(
            this, QMessageBox::Warning, successTitle + QStringLiteral("失败"),
            serverMessage.isEmpty()
                ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                : serverMessage);
        return;
    }

    showPlainMessage(this, QMessageBox::Information,
                     successTitle, successMessage);
    refresh();
    emit categoriesChanged();
}
