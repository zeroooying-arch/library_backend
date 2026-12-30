#include "chartwidget.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QRectF>

#include <algorithm>
#include <cmath>

namespace {

const QColor kAxisText(QStringLiteral("#64748B"));
const QColor kGrid(QStringLiteral("#E2E8F0"));
const QColor kNoData(QStringLiteral("#94A3B8"));

int niceMaximum(int maximum)
{
    if (maximum <= 0)
        return 4;
    if (maximum <= 4)
        return 4;
    const int rounded = ((maximum + 3) / 4) * 4;
    return rounded > 0 ? rounded : maximum;
}

} // namespace

VerticalBarChart::VerticalBarChart(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("verticalBarChart"));
    setMinimumHeight(145);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void VerticalBarChart::setData(const QStringList &labels,
                               const QVector<int> &firstValues,
                               const QVector<int> &secondValues)
{
    m_labels = labels;
    m_firstValues = firstValues;
    m_secondValues = secondValues;
    update();
}

void VerticalBarChart::clear()
{
    m_labels.clear();
    m_firstValues.clear();
    m_secondValues.clear();
    update();
}

QSize VerticalBarChart::sizeHint() const
{
    return QSize(460, 170);
}

QSize VerticalBarChart::minimumSizeHint() const
{
    return QSize(240, 145);
}

void VerticalBarChart::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QFont labelFont = font();
    labelFont.setPointSize(8);
    painter.setFont(labelFont);
    const QFontMetrics metrics(labelFont);

    const QColor borrowColor(QStringLiteral("#1E3A5F"));
    const QColor returnColor(QStringLiteral("#2F7D63"));

    // 图例放在顶部，避免和横轴标签争空间。
    const int legendY = 8;
    const int legendSquare = 9;
    int legendX = width() - 132;
    if (legendX < 8)
        legendX = 8;
    painter.setPen(Qt::NoPen);
    painter.setBrush(borrowColor);
    painter.drawRoundedRect(QRectF(legendX, legendY, legendSquare, legendSquare), 2, 2);
    painter.setPen(kAxisText);
    painter.drawText(QRectF(legendX + 13, legendY - 3, 42, 16),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("借阅"));
    painter.setPen(Qt::NoPen);
    painter.setBrush(returnColor);
    painter.drawRoundedRect(QRectF(legendX + 62, legendY, legendSquare, legendSquare), 2, 2);
    painter.setPen(kAxisText);
    painter.drawText(QRectF(legendX + 75, legendY - 3, 42, 16),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("归还"));

    const int leftMargin = 36;
    const int rightMargin = 10;
    const int topMargin = 28;
    const int bottomMargin = 26;
    const QRectF plotRect(leftMargin,
                          topMargin,
                          qMax(20, width() - leftMargin - rightMargin),
                          qMax(20, height() - topMargin - bottomMargin));

    if (m_labels.isEmpty()
        || m_firstValues.isEmpty()
        || m_secondValues.isEmpty()) {
        painter.setPen(kNoData);
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无数据"));
        return;
    }

    const int count = std::min({m_labels.size(), m_firstValues.size(),
                                m_secondValues.size()});
    int maximum = 0;
    for (int i = 0; i < count; ++i) {
        maximum = std::max(maximum, m_firstValues.at(i));
        maximum = std::max(maximum, m_secondValues.at(i));
    }
    const int axisMaximum = niceMaximum(maximum);

    // 横向网格线和纵轴刻度。
    const int tickCount = 4;
    QPen gridPen(kGrid);
    gridPen.setWidthF(1.0);
    painter.setFont(labelFont);
    for (int tick = 0; tick <= tickCount; ++tick) {
        const qreal ratio = qreal(tick) / qreal(tickCount);
        const qreal y = plotRect.bottom() - ratio * plotRect.height();
        painter.setPen(gridPen);
        painter.drawLine(QPointF(plotRect.left(), y),
                         QPointF(plotRect.right(), y));
        painter.setPen(kAxisText);
        const QString tickText =
            QString::number(qRound(axisMaximum * ratio));
        painter.drawText(QRectF(0, y - 8, leftMargin - 6, 16),
                         Qt::AlignRight | Qt::AlignVCenter, tickText);
    }

    if (maximum <= 0) {
        painter.setPen(kNoData);
        painter.drawText(plotRect, Qt::AlignCenter,
                         QStringLiteral("暂无借阅趋势数据"));
    }

    const qreal groupWidth = plotRect.width() / qreal(count);
    const qreal barWidth = qBound<qreal>(2.0, groupWidth * 0.26, 12.0);
    const qreal gap = groupWidth > 12.0 ? 2.0 : 1.0;

    for (int i = 0; i < count; ++i) {
        const qreal center = plotRect.left() + (qreal(i) + 0.5) * groupWidth;
        const qreal firstHeight =
            plotRect.height() * qreal(m_firstValues.at(i))
            / qreal(axisMaximum);
        const qreal secondHeight =
            plotRect.height() * qreal(m_secondValues.at(i))
            / qreal(axisMaximum);

        const QRectF firstRect(center - gap / 2.0 - barWidth,
                               plotRect.bottom() - firstHeight,
                               barWidth, firstHeight);
        painter.setPen(Qt::NoPen);
        painter.setBrush(borrowColor);
        painter.drawRoundedRect(firstRect, 2.0, 2.0);

        const QRectF secondRect(center + gap / 2.0,
                                plotRect.bottom() - secondHeight,
                                barWidth, secondHeight);
        painter.setBrush(returnColor);
        painter.drawRoundedRect(secondRect, 2.0, 2.0);
    }

    // 标签较多时按可用宽度抽稀；优先保留最后一个刻度，避免首尾日期互相覆盖。
    const int labelStep = qMax(1, int(std::ceil(double(count)
        / qMax(1.0, plotRect.width() / 64.0))));
    QVector<int> labelIndexes;
    for (int i = 0; i < count; i += labelStep)
        labelIndexes.append(i);
    if (!labelIndexes.isEmpty() && labelIndexes.last() != count - 1)
        labelIndexes.append(count - 1);

    QVector<int> visibleLabels;
    const qreal minimumLabelGap = 58.0;
    for (int i : labelIndexes) {
        if (!visibleLabels.isEmpty()) {
            const int previous = visibleLabels.last();
            const qreal previousCenter =
                plotRect.left() + (qreal(previous) + 0.5) * groupWidth;
            const qreal center =
                plotRect.left() + (qreal(i) + 0.5) * groupWidth;
            if (center - previousCenter < minimumLabelGap) {
                if (i == count - 1)
                    visibleLabels.removeLast();
                else
                    continue;
            }
        }
        visibleLabels.append(i);
    }

    const qreal labelWidth = 66.0;
    painter.setPen(kAxisText);
    for (int i : visibleLabels) {
        const qreal center = plotRect.left() + (qreal(i) + 0.5) * groupWidth;
        const QString label = metrics.elidedText(m_labels.at(i), Qt::ElideRight,
                                                 int(labelWidth) - 4);
        painter.drawText(QRectF(center - labelWidth / 2.0,
                                plotRect.bottom() + 6, labelWidth, 18),
                         Qt::AlignHCenter | Qt::AlignTop, label);
    }
}

HorizontalBarChart::HorizontalBarChart(QWidget *parent)
    : QWidget(parent)
    , m_barColor(QStringLiteral("#1E3A5F"))
{
    setObjectName(QStringLiteral("horizontalBarChart"));
    setMinimumHeight(122);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void HorizontalBarChart::setData(const QStringList &labels,
                                 const QVector<int> &values,
                                 const QColor &barColor)
{
    m_labels = labels;
    m_values = values;
    m_barColor = barColor;
    update();
}

void HorizontalBarChart::clear()
{
    m_labels.clear();
    m_values.clear();
    update();
}

QSize HorizontalBarChart::sizeHint() const
{
    return QSize(360, 170);
}

QSize HorizontalBarChart::minimumSizeHint() const
{
    return QSize(220, 122);
}

void HorizontalBarChart::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QFont labelFont = font();
    labelFont.setPointSize(8);
    painter.setFont(labelFont);
    const QFontMetrics metrics(labelFont);

    if (m_labels.isEmpty() || m_values.isEmpty()) {
        painter.setPen(kNoData);
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无数据"));
        return;
    }

    const int count = std::min(m_labels.size(), m_values.size());
    const int leftMargin = 96;
    const int rightMargin = 32;
    const int topMargin = 6;
    const int bottomMargin = 6;
    const QRectF plotRect(leftMargin,
                          topMargin,
                          qMax(20, width() - leftMargin - rightMargin),
                          qMax(20, height() - topMargin - bottomMargin));

    int maximum = 0;
    for (int i = 0; i < count; ++i)
        maximum = std::max(maximum, m_values.at(i));
    if (maximum <= 0)
        maximum = 1;

    const qreal rowHeight = plotRect.height() / qreal(count);
    const qreal barHeight = qBound<qreal>(5.0, rowHeight * 0.56, 14.0);
    const QColor trackColor(QStringLiteral("#EDF2F7"));

    for (int i = 0; i < count; ++i) {
        const qreal centerY = plotRect.top() + (qreal(i) + 0.5) * rowHeight;
        const QRectF labelRect(0, centerY - 9, leftMargin - 8, 18);
        painter.setPen(QColor(QStringLiteral("#334155")));
        const QString label = metrics.elidedText(m_labels.at(i), Qt::ElideRight,
                                                 labelRect.width());
        painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter, label);

        const QRectF trackRect(plotRect.left(),
                               centerY - barHeight / 2.0,
                               plotRect.width(), barHeight);
        painter.setPen(Qt::NoPen);
        painter.setBrush(trackColor);
        painter.drawRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);

        const qreal valueWidth =
            plotRect.width() * qreal(m_values.at(i)) / qreal(maximum);
        if (valueWidth > 0.0) {
            const QRectF barRect(plotRect.left(),
                                 centerY - barHeight / 2.0,
                                 qMax<qreal>(2.0, valueWidth), barHeight);
            painter.setBrush(m_barColor);
            painter.drawRoundedRect(barRect, barHeight / 2.0, barHeight / 2.0);
        }

        painter.setPen(QColor(QStringLiteral("#475569")));
        painter.drawText(QRectF(plotRect.right() + 4, centerY - 9, rightMargin - 6, 18),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QString::number(m_values.at(i)));
    }
}
