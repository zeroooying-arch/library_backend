#ifndef BOOKDETAILDIALOG_H
#define BOOKDETAILDIALOG_H

#include <QDialog>

class ApiClient;
class QLabel;
class QNetworkReply;
class QPushButton;

class BookDetailDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BookDetailDialog(ApiClient *apiClient,
                              int bookId,
                              QWidget *parent = nullptr);

signals:
    void bookBorrowed();

private:
    void loadBook();
    void handleBookReply(QNetworkReply *reply);
    void borrowBook();
    void handleBorrowReply(QNetworkReply *reply);

    ApiClient *m_apiClient;
    int m_bookId;

    QLabel *m_titleLabel;
    QLabel *m_authorLabel;
    QLabel *m_categoryLabel;
    QLabel *m_isbnLabel;
    QLabel *m_publisherLabel;
    QLabel *m_publishDateLabel;
    QLabel *m_priceLabel;
    QLabel *m_totalStockLabel;
    QLabel *m_availableStockLabel;
    QLabel *m_statusLabel;
    QLabel *m_descriptionLabel;
    QPushButton *m_borrowButton;
};

#endif // BOOKDETAILDIALOG_H
