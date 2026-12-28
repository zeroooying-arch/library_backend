#ifndef BOOKBROWSEPAGE_H
#define BOOKBROWSEPAGE_H

#include <QWidget>

class ApiClient;
class QComboBox;
class QJsonArray;
class QNetworkReply;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class BookBrowsePage : public QWidget
{
    Q_OBJECT

public:
    explicit BookBrowsePage(ApiClient *apiClient, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void loadCategories();
    void loadBooks(int page);
    void handleCategoriesReply(QNetworkReply *reply);
    void handleBooksReply(QNetworkReply *reply);
    void fillBookTable(const QJsonArray &items);
    ApiClient *m_apiClient;
    QLineEdit *m_searchEdit;
    QComboBox *m_categoryCombo;
    QPushButton *m_searchButton;
    QPushButton *m_resetButton;
    QTableWidget *m_bookTable;
    QLabel *m_summaryLabel;
    QPushButton *m_prevButton;
    QPushButton *m_nextButton;
    QLabel *m_pageLabel;
    int m_currentPage = 1;
    int m_pageSize = 10;
    int m_total = 0;
    int m_totalPages = 0;
};

#endif // BOOKBROWSEPAGE_H