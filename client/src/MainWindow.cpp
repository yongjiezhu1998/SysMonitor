#include "MainWindow.hpp"

#include "SysMonConnection.hpp"
#include "TrendWidget.hpp"
#include "protocol.hpp"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QToolBar>
#include <QVector>

#include <algorithm>
#include <cmath>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    conn_ = new SysMonConnection(this);

    auto *tb = new QToolBar;
    tb->addWidget(new QLabel(tr("Host:")));
    hostInput_ = new QLineEdit(QStringLiteral("127.0.0.1"));
    hostInput_->setMaximumWidth(180);
    tb->addWidget(hostInput_);
    tb->addWidget(new QLabel(tr("Port:")));
    portInput_ = new QSpinBox;
    portInput_->setRange(1, 65535);
    portInput_->setValue(sysmon::protocol::kDefaultPort);
    tb->addWidget(portInput_);
    auto *connectBtn = new QPushButton(tr("Connect"));
    tb->addWidget(connectBtn);
    addToolBar(tb);

    auto *tabs = new QTabWidget;
    setCentralWidget(tabs);

    auto *dash = new QWidget;
    auto *dashLay = new QVBoxLayout(dash);
    auto *metricsRow = new QHBoxLayout;
    cpuLabel_ = new QLabel(tr("CPU: —"));
    memLabel_ = new QLabel(tr("Memory: —"));
    diskLabel_ = new QLabel(tr("Disk: —"));
    netLabel_ = new QLabel(tr("Network: —"));
    metricsRow->addWidget(cpuLabel_);
    metricsRow->addWidget(memLabel_);
    metricsRow->addWidget(diskLabel_);
    metricsRow->addWidget(netLabel_);
    dashLay->addLayout(metricsRow);

    setupTrends_();
    auto *split = new QSplitter(Qt::Vertical);
    split->addWidget(resTrend_);
    split->addWidget(netTrend_);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);
    dashLay->addWidget(split, 1);

    tabs->addTab(dash, tr("Dashboard"));

    auto *procWidget = new QWidget;
    auto *procLay = new QVBoxLayout(procWidget);
    auto *procBar = new QHBoxLayout;
    auto *refreshBtn = new QPushButton(tr("Refresh"));
    auto *killBtn = new QPushButton(tr("Terminate (SIGTERM)"));
    procBar->addWidget(refreshBtn);
    procBar->addWidget(killBtn);
    procBar->addStretch(1);
    procLay->addLayout(procBar);
    procTable_ = new QTableWidget;
    procTable_->setColumnCount(4);
    procTable_->setHorizontalHeaderLabels({tr("PID"), tr("Name"), tr("RSS (kB)"), tr("Command")});
    procTable_->horizontalHeader()->setStretchLastSection(true);
    procLay->addWidget(procTable_);
    tabs->addTab(procWidget, tr("Processes"));

    auto *logWidget = new QWidget;
    auto *logLay = new QVBoxLayout(logWidget);
    auto *logBar = new QHBoxLayout;
    auto *startLogBtn = new QPushButton(tr("Start journal tail"));
    auto *stopLogBtn = new QPushButton(tr("Stop tail"));
    logBar->addWidget(startLogBtn);
    logBar->addWidget(stopLogBtn);
    logBar->addStretch(1);
    logLay->addLayout(logBar);
    logEdit_ = new QPlainTextEdit;
    logEdit_->setReadOnly(true);
    logEdit_->setMaximumBlockCount(5000);
    logLay->addWidget(logEdit_);
    tabs->addTab(logWidget, tr("Logs"));

    auto *shellWidget = new QWidget;
    auto *shellLay = new QVBoxLayout(shellWidget);
    shellOut_ = new QPlainTextEdit;
    shellOut_->setReadOnly(true);
    shellLay->addWidget(shellOut_);
    auto *shellRow = new QHBoxLayout;
    shellCmd_ = new QLineEdit;
    shellCmd_->setPlaceholderText(tr("command (server must allow shell)"));
    auto *runShellBtn = new QPushButton(tr("Run"));
    shellRow->addWidget(shellCmd_);
    shellRow->addWidget(runShellBtn);
    shellLay->addLayout(shellRow);
    tabs->addTab(shellWidget, tr("Remote shell"));

    connect(connectBtn, &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(conn_, &SysMonConnection::connected, this, [this] {
        conn_->sendHandshake();
        conn_->subscribeMetrics(1000);
    });
    connect(conn_, &SysMonConnection::handshakeReceived, this, &MainWindow::onHandshake);
    connect(conn_, &SysMonConnection::metricsReceived, this, &MainWindow::onMetrics);
    connect(conn_, &SysMonConnection::processesReceived, this, &MainWindow::onProcesses);
    connect(conn_, &SysMonConnection::logLineReceived, this, &MainWindow::onLogLine);
    connect(conn_, &SysMonConnection::shellOutputReceived, this, &MainWindow::onShellOutput);
    connect(conn_, &SysMonConnection::errorOccurred, this, &MainWindow::onErr);
    connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshProcesses);
    connect(killBtn, &QPushButton::clicked, this, &MainWindow::killSelectedProcess);
    connect(startLogBtn, &QPushButton::clicked, this, [this] {
        if (conn_->isConnected())
            conn_->tailLogs(QStringLiteral("journal"), {});
    });
    connect(stopLogBtn, &QPushButton::clicked, this, [this] {
        if (conn_->isConnected())
            conn_->stopTailLogs();
    });
    connect(runShellBtn, &QPushButton::clicked, this, [this] {
        if (!conn_->isConnected())
            return;
        if (!shellEnabled_) {
            QMessageBox::warning(this, tr("SysMon"), tr("Shell is disabled on server."));
            return;
        }
        conn_->execShell(shellCmd_->text());
    });

    setWindowTitle(tr("SysMon"));
    resize(960, 720);
}

void MainWindow::setupTrends_()
{
    resTrend_ = new TrendWidget;
    resTrend_->setTitle(tr("Resources (%)"));
    resTrend_->setYLabel(tr("%"));
    resTrend_->setSeriesCount(3, {tr("CPU"), tr("Memory"), tr("Disk")});

    netTrend_ = new TrendWidget;
    netTrend_->setTitle(tr("Network (Mbps)"));
    netTrend_->setYLabel(tr("Mbps"));
    netTrend_->setSeriesCount(2, {tr("RX"), tr("TX")});
}

void MainWindow::onConnectClicked()
{
    if (conn_->isConnected()) {
        conn_->disconnect();
        return;
    }
    conn_->connectToHost(hostInput_->text().trimmed(),
                         static_cast<quint16>(portInput_->value()));
}

void MainWindow::onHandshake(const QJsonObject &obj)
{
    shellEnabled_ = obj.value(QString::fromUtf8(sysmon::protocol::kKeyShellEnabled)).toBool();
}

void MainWindow::onMetrics(const QJsonObject &data)
{
    const double cpu = data.value(QStringLiteral("cpu_percent")).toDouble();
    const double mem = data.value(QStringLiteral("memory_percent")).toDouble();
    const double disk = data.value(QStringLiteral("disk_percent")).toDouble();
    const double rx = data.value(QStringLiteral("net_rx_mbps")).toDouble();
    const double tx = data.value(QStringLiteral("net_tx_mbps")).toDouble();

    cpuLabel_->setText(tr("CPU: %1%").arg(cpu, 0, 'f', 1));
    memLabel_->setText(tr("Memory: %1%").arg(mem, 0, 'f', 1));
    diskLabel_->setText(tr("Disk: %1%").arg(disk, 0, 'f', 1));
    netLabel_->setText(tr("Network RX: %1 Mbps  TX: %2 Mbps")
                           .arg(rx, 0, 'f', 3)
                           .arg(tx, 0, 'f', 3));

    resTrend_->pushValues({cpu, mem, disk});
    netTrend_->pushValues({rx, tx});
}

void MainWindow::onProcesses(const QJsonArray &arr)
{
    procTable_->setRowCount(0);
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        const int row = procTable_->rowCount();
        procTable_->insertRow(row);
        procTable_->setItem(row, 0, new QTableWidgetItem(QString::number(o.value(QStringLiteral("pid")).toInt())));
        procTable_->setItem(row, 1, new QTableWidgetItem(o.value(QStringLiteral("name")).toString()));
        procTable_->setItem(row, 2, new QTableWidgetItem(QString::number(o.value(QStringLiteral("rss_kb")).toInt())));
        procTable_->setItem(row, 3, new QTableWidgetItem(o.value(QStringLiteral("cmdline")).toString()));
    }
}

void MainWindow::onLogLine(const QString &line)
{
    logEdit_->appendPlainText(line);
}

void MainWindow::onShellOutput(const QString &out)
{
    shellOut_->appendPlainText(out);
}

void MainWindow::onErr(const QString &msg)
{
    statusBar()->showMessage(msg, 5000);
}

void MainWindow::refreshProcesses()
{
    if (conn_->isConnected())
        conn_->listProcesses();
}

void MainWindow::killSelectedProcess()
{
    const auto rows = procTable_->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    const int pid = procTable_->item(rows.front().row(), 0)->text().toInt();
    if (QMessageBox::question(this, tr("Confirm"), tr("Send SIGTERM to PID %1?").arg(pid))
        != QMessageBox::Yes)
        return;
    if (conn_->isConnected())
        conn_->killProcess(pid, 15);
}
