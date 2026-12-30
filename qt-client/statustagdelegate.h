#ifndef STATUSTAGDELEGATE_H
#define STATUSTAGDELEGATE_H

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QModelIndex>
#include <QPainter>
#include <QRect>
#include <QString>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>

class StatusTagDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);

        const QString text = index.data(Qt::DisplayRole).toString();
        if (text.isEmpty())
            return;

        QColor background;
        QColor foreground;

        if (text == QStringLiteral("在架") || text == QStringLiteral("上架")
            || text == QStringLiteral("正常")) {
            background = QColor(QStringLiteral("#DCFCE7"));
            foreground = QColor(QStringLiteral("#15803D"));
        } else if (text == QStringLiteral("借阅中")) {
            background = QColor(QStringLiteral("#DBEAFE"));
            foreground = QColor(QStringLiteral("#1D4ED8"));
        } else if (text == QStringLiteral("即将到期")) {
            background = QColor(QStringLiteral("#FEF3C7"));
            foreground = QColor(QStringLiteral("#B45309"));
        } else if (text == QStringLiteral("已归还")) {
            background = QColor(QStringLiteral("#E2E8F0"));
            foreground = QColor(QStringLiteral("#475569"));
        } else if (text == QStringLiteral("已下架")
                   || text == QStringLiteral("已停用")
                   || text == QStringLiteral("已逾期")) {
            background = QColor(QStringLiteral("#FEE2E2"));
            foreground = QColor(QStringLiteral("#B91C1C"));
        } else {
            background = QColor(QStringLiteral("#E2E8F0"));
            foreground = QColor(QStringLiteral("#475569"));
        }

        QFont font = option.font;
        font.setBold(true);
        QFontMetrics metrics(font);
        const int tagWidth = metrics.horizontalAdvance(text) + 24;
        const int tagHeight = 28;
        const QRect tagRect(option.rect.center().x() - tagWidth / 2,
                            option.rect.center().y() - tagHeight / 2,
                            tagWidth, tagHeight);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(Qt::NoPen);
        painter->setBrush(background);
        painter->drawRoundedRect(tagRect, tagHeight / 2, tagHeight / 2);
        painter->setFont(font);
        painter->setPen(foreground);
        painter->drawText(tagRect, Qt::AlignCenter, text);
        painter->restore();
    }
};

#endif // STATUSTAGDELEGATE_H