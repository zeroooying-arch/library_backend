#ifndef EMPTYTABLEHELPER_H
#define EMPTYTABLEHELPER_H

#include <QAbstractItemModel>
#include <QEvent>
#include <QLabel>
#include <QObject>
#include <QTableWidget>

class EmptyTableHelper : public QObject
{
public:
    explicit EmptyTableHelper(QTableWidget *table,
                              const QString &title,
                              const QString &hint = QString())
        : QObject(table)
        , m_table(table)
        , m_label(new QLabel(table->viewport()))
    {
        m_label->setObjectName(QStringLiteral("emptyStateLabel"));
        m_label->setAlignment(Qt::AlignCenter);
        m_label->setWordWrap(true);
        m_label->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        m_label->setStyleSheet(QStringLiteral("background-color: transparent;"));
        m_label->setTextFormat(Qt::RichText);

        QString html = QStringLiteral(
            "<div style='font-size:15px; color:#475569;'><b>%1</b></div>")
            .arg(title.toHtmlEscaped());
        if (!hint.isEmpty()) {
            html += QStringLiteral(
                "<div style='font-size:13px; color:#94A3B8;'>%1</div>")
                .arg(hint.toHtmlEscaped());
        }
        m_label->setText(html);

        table->viewport()->installEventFilter(this);
        QAbstractItemModel *model = table->model();
        connect(model, &QAbstractItemModel::rowsInserted,
                this, &EmptyTableHelper::refresh);
        connect(model, &QAbstractItemModel::rowsRemoved,
                this, &EmptyTableHelper::refresh);
        connect(model, &QAbstractItemModel::modelReset,
                this, &EmptyTableHelper::refresh);
        refresh();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_table->viewport() && event->type() == QEvent::Resize)
            refresh();
        return QObject::eventFilter(watched, event);
    }

private:
    void refresh()
    {
        const bool empty = (m_table->rowCount() == 0);
        m_label->setVisible(empty);
        if (empty) {
            m_label->setGeometry(m_table->viewport()->rect());
            m_label->raise();
        }
    }

    QTableWidget *m_table;
    QLabel *m_label;
};

#endif // EMPTYTABLEHELPER_H
