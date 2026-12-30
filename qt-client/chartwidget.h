#ifndef CHARTWIDGET_H
#define CHARTWIDGET_H

#include <QColor>
#include <QStringList>
#include <QVector>
#include <QWidget>

// 统计页使用的轻量图表控件：不依赖 Qt Charts，直接使用 QPainter 绘制。
class VerticalBarChart : public QWidget
{
public:
    explicit VerticalBarChart(QWidget *parent = nullptr);

    void setData(const QStringList &labels,
                 const QVector<int> &firstValues,
                 const QVector<int> &secondValues);
    void clear();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QStringList m_labels;
    QVector<int> m_firstValues;
    QVector<int> m_secondValues;
};

class HorizontalBarChart : public QWidget
{
public:
    explicit HorizontalBarChart(QWidget *parent = nullptr);

    void setData(const QStringList &labels,
                 const QVector<int> &values,
                 const QColor &barColor = QColor(QStringLiteral("#1E3A5F")));
    void clear();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QStringList m_labels;
    QVector<int> m_values;
    QColor m_barColor;
};

#endif // CHARTWIDGET_H
