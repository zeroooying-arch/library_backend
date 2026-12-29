#ifndef DIALOGCHROME_H
#define DIALOGCHROME_H

#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

namespace DialogChrome {

inline QFrame *makeHeader(QWidget *parent,
                          const QString &title,
                          const QString &subtitle)
{
    auto *header = new QFrame(parent);
    header->setObjectName(QStringLiteral("dialogHeader"));

    auto *layout = new QVBoxLayout(header);
    layout->setContentsMargins(28, 22, 28, 16);
    layout->setSpacing(4);

    auto *titleLabel = new QLabel(title, header);
    titleLabel->setObjectName(QStringLiteral("dialogTitle"));

    auto *subtitleLabel = new QLabel(subtitle, header);
    subtitleLabel->setObjectName(QStringLiteral("dialogSubtitle"));
    subtitleLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(subtitleLabel);
    return header;
}

inline QWidget *makeBody(QWidget *parent)
{
    auto *body = new QWidget(parent);
    body->setObjectName(QStringLiteral("dialogBody"));
    return body;
}

inline QFrame *makeFooter(QWidget *parent, QDialogButtonBox *buttonBox)
{
    auto *footer = new QFrame(parent);
    footer->setObjectName(QStringLiteral("dialogFooter"));

    auto *layout = new QHBoxLayout(footer);
    layout->setContentsMargins(28, 12, 28, 16);
    layout->setSpacing(0);
    layout->addStretch();
    layout->addWidget(buttonBox);
    return footer;
}

} // namespace DialogChrome

#endif // DIALOGCHROME_H
