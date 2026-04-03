#pragma once

#include <QWidget>
#include <QVector>

/** 简易多序列折线图（不依赖 Qt Charts） */
class TrendWidget : public QWidget {
    Q_OBJECT
public:
    explicit TrendWidget(QWidget *parent = nullptr);

    void setTitle(const QString &t);
    void setYLabel(const QString &y);
    void setSeriesCount(int n, const QStringList &names);
    void pushValues(const QVector<double> &values);
    void clearData();

    static constexpr int kMaxPoints = 120;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString title_;
    QString yLabel_;
    QStringList names_;
    QVector<QVector<double>> series_;
    double minY_ = 0.0;
    double maxY_ = 1.0;
};
