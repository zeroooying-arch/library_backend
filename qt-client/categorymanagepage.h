#ifndef CATEGORYMANAGEPAGE_H
#define CATEGORYMANAGEPAGE_H

#include <QJsonArray>
#include <QWidget>

class ApiClient;
class QLabel;
class QNetworkReply;
class QPushButton;
class QTableWidget;

class CategoryManagePage : public QWidget
{
    Q_OBJECT

public:
    explicit CategoryManagePage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

signals:
    void categoriesChanged();

private:
    void addCategory();
    void editCategory(int categoryId, const QString &name,
                      const QString &description);
    void deleteCategory(int categoryId, const QString &name);
    void handleCategoriesReply(QNetworkReply *reply);
    void handleMutationReply(QNetworkReply *reply,
                             const QString &successTitle,
                             const QString &successMessage);
    void fillTable(const QJsonArray &items);

    ApiClient *m_apiClient;
    QPushButton *m_addButton;
    QPushButton *m_refreshButton;
    QTableWidget *m_table;
    QLabel *m_summaryLabel;
};

#endif // CATEGORYMANAGEPAGE_H
