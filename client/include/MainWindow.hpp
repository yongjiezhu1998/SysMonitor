#pragma once

#include <QMainWindow>

class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;
class QPlainTextEdit;
class SysMonConnection;
class TrendWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onConnectClicked();
    void onHandshake(const QJsonObject &obj);
    void onMetrics(const QJsonObject &data);
    void onProcesses(const QJsonArray &arr);
    void onLogLine(const QString &line);
    void onShellOutput(const QString &out);
    void onErr(const QString &msg);
    void refreshProcesses();
    void killSelectedProcess();

private:
    void setupTrends_();

    SysMonConnection *conn_ = nullptr;

    QLineEdit *hostInput_ = nullptr;
    QSpinBox *portInput_ = nullptr;

    QLabel *cpuLabel_ = nullptr;
    QLabel *memLabel_ = nullptr;
    QLabel *diskLabel_ = nullptr;
    QLabel *netLabel_ = nullptr;

    TrendWidget *resTrend_ = nullptr;
    TrendWidget *netTrend_ = nullptr;

    QTableWidget *procTable_ = nullptr;
    QPlainTextEdit *logEdit_ = nullptr;
    QPlainTextEdit *shellOut_ = nullptr;
    QLineEdit *shellCmd_ = nullptr;

    bool shellEnabled_ = false;
};
