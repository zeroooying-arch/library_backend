#ifndef BOOKMANAGEPAGE_H
#define BOOKMANAGEPAGE_H

#include <QJsonArray>
#include <QPointer>
#include <QPushButton>
#include <QWidget>

class ApiClient;
class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkReply;
class QTableWidget;

class BookManagePage : public QWidget
{
    Q_OBJECT

public:
    explicit BookManagePage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void loadCategories();
    void handleCategoriesReply(QNetworkReply *reply);
    void loadBooks(int page);
    void handleBooksReply(QNetworkReply *reply);
    void fillTable(const QJsonArray &items);
    void openAddDialog();
    void editBook(int bookId);
    void handleBookDetailReply(QNetworkReply *reply);
    void toggleBookStatus(int bookId, const QString &title,
                          const QString &currentStatus,
                          QPointer<QPushButton> button);
    void handleStatusReply(QNetworkReply *reply, const QString &title,
                           const QString &newStatus,
                           QPointer<QPushButton> button);

    ApiClient *m_apiClient;
    QLineEdit *m_keywordEdit;
    QComboBox *m_categoryCombo;
    QComboBox *m_statusCombo;
    QPushButton *m_searchButton;
    QPushButton *m_resetButton;
    QPushButton *m_addButton;
    QTableWidget *m_bookTable;
    QLabel *m_summaryLabel;
    QPushButton *m_prevButton;
    QPushButton *m_nextButton;
    QLabel *m_pageLabel;
    QJsonArray m_categories;
    int m_currentPage = 1;
    int m_pageSize = 10;
    int m_total = 0;
    int m_totalPages = 0;
};

#endif // BOOKMANAGEPAGE_H
