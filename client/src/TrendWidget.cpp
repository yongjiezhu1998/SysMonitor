#include "TrendWidget.hpp"

#include <QPainter>
#include <QPaintEvent>

#include <algorithm>
#include <cmath>

TrendWidget::TrendWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(160);
}

void TrendWidget::setTitle(const QString &t)
{
    title_ = t;
    update();
}

void TrendWidget::setYLabel(const QString &y)
{
    yLabel_ = y;
    update();
}

void TrendWidget::setSeriesCount(int n, const QStringList &names)
{
    series_.clear();
    series_.resize(std::max(0, n));
    names_ = names;
    update();
}

void TrendWidget::pushValues(const QVector<double> &values)
{
    if (values.size() != series_.size())
        return;
    for (int i = 0; i < values.size(); ++i) {
        series_[i].append(values[i]);
        while (series_[i].size() > kMaxPoints)
            series_[i].removeFirst();
    }

    minY_ = 0.0;
    maxY_ = 1.0;
    for (const auto &s : series_) {
        for (double v : s) {
            minY_ = std::min(minY_, v);
            maxY_ = std::max(maxY_, v);
        }
    }
    if (std::abs(maxY_ - minY_) < 1e-9)
        maxY_ = minY_ + 1.0;
    update();
}

void TrendWidget::clearData()
{
    for (auto &s : series_)
        s.clear();
    update();
}

void TrendWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.fillRect(rect(), palette().base());

    const int marginL = 48;
    const int marginR = 12;
    const int marginT = 28;
    const int marginB = 28;
    const QRect plot(marginL, marginT, width() - marginL - marginR, height() - marginT - marginB);

    p.setPen(palette().color(QPalette::Text));
    p.drawText(rect().adjusted(marginL, 4, -marginR, 0), Qt::AlignCenter, title_);
    p.save();
    p.translate(marginL / 2, marginT + plot.height() / 2);
    p.rotate(-90);
    p.drawText(QRect(-plot.height() / 2, -10, plot.height(), 20), Qt::AlignCenter, yLabel_);
    p.restore();

    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.drawRect(plot);

    static const QColor colors[] = {
        QColor(220, 50, 50),
        QColor(50, 120, 220),
        QColor(80, 160, 80),
        QColor(200, 120, 40),
        QColor(160, 80, 200),
    };

    const int nSeries = series_.size();
    for (int si = 0; si < nSeries; ++si) {
        const auto &s = series_[si];
        if (s.size() < 2)
            continue;
        p.setPen(QPen(colors[si % 5], 2));
        const qsizetype denom = std::max<qsizetype>(s.size() - 1, 1);
        for (int i = 1; i < s.size(); ++i) {
            const double x0 = plot.left() + (i - 1) * plot.width() / static_cast<double>(denom);
            const double x1 = plot.left() + i * plot.width() / static_cast<double>(denom);
            const double y0 = plot.bottom() - (s[i - 1] - minY_) / (maxY_ - minY_) * plot.height();
            const double y1 = plot.bottom() - (s[i] - minY_) / (maxY_ - minY_) * plot.height();
            p.drawLine(QPointF(x0, y0), QPointF(x1, y1));
        }
    }

    int ly = marginT + 8;
    for (int si = 0; si < nSeries && si < names_.size(); ++si) {
        p.setPen(colors[si % 5]);
        p.drawText(marginL + plot.width() - 160, ly, names_[si]);
        ly += 14;
    }
}
