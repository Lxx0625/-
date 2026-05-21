#include "mainwindow.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QSplitter>
#include <QSerialPortInfo>
#include <QFileDialog>
#include <QTextStream>
#include <QDateTime>
#include <QMessageBox>
#include <QPalette>
#include <QScrollBar>
#include <QToolBar>
#include <QStatusBar>
#include <QFrame>

// ─────────────────────────────────────────────────────────────
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("NanoPower Monitor  ·  TENG + EMG  ·  STM32F103");
    setMinimumSize(1280, 780);
    resize(1440, 860);

    applyDarkStyle();
    initCharts();   // 先建 series/chart 对象
    buildUI();      // 再把 chartView 放进布局

    // 串口工作线程
    m_thread = new QThread(this);
    m_worker = new SerialWorker();
    m_worker->moveToThread(m_thread);
    m_thread->start();

    connect(m_worker, &SerialWorker::frameReceived,
            this,     &MainWindow::onFrameReceived, Qt::QueuedConnection);
    connect(m_worker, &SerialWorker::rawDataReceived,
            this,     &MainWindow::onRawData,        Qt::QueuedConnection);
    connect(m_worker, &SerialWorker::portOpened,
            this,     &MainWindow::onPortOpened,     Qt::QueuedConnection);
    connect(m_worker, &SerialWorker::portClosed,
            this,     &MainWindow::onPortClosed,     Qt::QueuedConnection);
    connect(m_worker, &SerialWorker::errorOccurred,
            this,     &MainWindow::onSerialError,    Qt::QueuedConnection);

    refreshPortList();
    statusBar()->showMessage("就绪 — 请选择串口并点击连接");
}

MainWindow::~MainWindow()
{
    if (m_thread) {
        QMetaObject::invokeMethod(m_worker, "closePort", Qt::QueuedConnection);
        m_thread->quit();
        m_thread->wait(2000);
        delete m_worker;
    }
}

// ─────────────────────────────────────────────────────────────
//  深色主题
// ─────────────────────────────────────────────────────────────
void MainWindow::applyDarkStyle()
{
    qApp->setStyle("Fusion");
    QPalette p;
    p.setColor(QPalette::Window,          QColor(10,  14,  26));
    p.setColor(QPalette::WindowText,      QColor(210, 220, 235));
    p.setColor(QPalette::Base,            QColor(6,   12,  24));
    p.setColor(QPalette::AlternateBase,   QColor(15,  22,  40));
    p.setColor(QPalette::Text,            QColor(210, 220, 235));
    p.setColor(QPalette::Button,          QColor(20,  30,  55));
    p.setColor(QPalette::ButtonText,      QColor(180, 200, 225));
    p.setColor(QPalette::Highlight,       QColor(0,   130, 170));
    p.setColor(QPalette::HighlightedText, Qt::white);
    qApp->setPalette(p);

    setStyleSheet(R"(
        QMainWindow,QWidget{background:#0a0e1a;color:#d2dceb;}
        QGroupBox{
            border:1px solid #1e2d4a;border-radius:5px;
            margin-top:14px;font-size:10px;color:#3a6a8a;letter-spacing:1px;
        }
        QGroupBox::title{subcontrol-origin:margin;left:10px;padding:0 4px;}
        QPushButton{
            background:#0f1c35;border:1px solid #1e3a5a;border-radius:4px;
            padding:5px 14px;color:#8ab4d4;font-size:12px;
        }
        QPushButton:hover{background:#142540;border-color:#2a6090;color:#c0dcf0;}
        QPushButton:pressed{background:#0a1428;}
        QPushButton#btnConnect{background:#0a2a18;border-color:#1a5c30;color:#3de87a;font-weight:bold;}
        QPushButton#btnConnect:hover{background:#0e3820;}
        QComboBox{
            background:#0f1c35;border:1px solid #1e3a5a;border-radius:4px;
            padding:4px 8px;color:#8ab4d4;
        }
        QComboBox QAbstractItemView{background:#0f1c35;border:1px solid #1e3a5a;color:#8ab4d4;}
        QTextEdit{
            background:#060c18;border:1px solid #1e2d4a;border-radius:4px;
            color:#4fc870;font-family:"Consolas","Courier New",monospace;font-size:11px;
        }
        QProgressBar{
            background:#0d1a2e;border:1px solid #1e3a5a;border-radius:4px;
            text-align:center;height:10px;
        }
        QProgressBar::chunk{border-radius:3px;}
        QSplitter::handle{background:#1e2d4a;}
        QStatusBar{border-top:1px solid #1e2d4a;font-size:11px;color:#4a7fa0;}
        QToolBar{background:#0a1020;border-bottom:1px solid #1e2d4a;spacing:8px;}
        QScrollBar:vertical{background:#060c18;width:8px;}
        QScrollBar::handle:vertical{background:#1e3a5a;border-radius:4px;}
    )");
}

// ─────────────────────────────────────────────────────────────
//  辅助: 创建数值标签
// ─────────────────────────────────────────────────────────────
static QLabel *makeValLabel(const QString &initText, const QString &color)
{
    QLabel *l = new QLabel(initText);
    l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    l->setStyleSheet(QString(
        "QLabel{color:%1;background:#060c18;border:1px solid #1e2d4a;"
        "border-radius:3px;padding:3px 7px;"
        "font-family:'Consolas','Courier New',monospace;"
        "font-size:15px;font-weight:bold;}").arg(color));
    return l;
}

// ─────────────────────────────────────────────────────────────
//  左侧面板
// ─────────────────────────────────────────────────────────────
QWidget *MainWindow::buildLeftPanel()
{
    QWidget *w = new QWidget;
    w->setFixedWidth(250);
    auto *vl = new QVBoxLayout(w);
    vl->setSpacing(7);
    vl->setContentsMargins(0, 0, 4, 0);

    // ── 串口控制 ──
    auto *grpPort = new QGroupBox("SERIAL PORT");
    auto *gl = new QGridLayout(grpPort);
    gl->setSpacing(5);
    m_cbPort    = new QComboBox;
    m_cbBaud    = new QComboBox;
    m_btnRefresh  = new QPushButton("↻");
    m_btnRefresh->setFixedWidth(28);
    m_btnConnect  = new QPushButton("▶  连接");
    m_btnConnect->setObjectName("btnConnect");
    m_cbBaud->addItems({"115200","57600","38400","9600"});
    gl->addWidget(new QLabel("端口:"),    0, 0);
    gl->addWidget(m_cbPort,              0, 1);
    gl->addWidget(m_btnRefresh,          0, 2);
    gl->addWidget(new QLabel("波特率:"), 1, 0);
    gl->addWidget(m_cbBaud,              1, 1, 1, 2);
    gl->addWidget(m_btnConnect,          2, 0, 1, 3);

    // ── 风速 + 模式 ──
    auto *grpWind = new QGroupBox("WIND  &  MODE");
    auto *wl = new QVBoxLayout(grpWind);
    wl->setSpacing(5);
    m_lblWind = makeValLabel("--.- m/s", "#60a5fa");
    m_lblMode = new QLabel("─── OFFLINE ───");
    m_lblMode->setAlignment(Qt::AlignCenter);
    m_lblMode->setStyleSheet(
        "font-size:11px;font-weight:bold;letter-spacing:1px;padding:5px;"
        "border-radius:4px;background:#0d1a2e;color:#3a5a7a;");
    wl->addWidget(m_lblWind);
    wl->addWidget(m_lblMode);

    // ── TENG ──
    auto *grpTeng = new QGroupBox("TENG  摩擦纳米发电机");
    auto *tl = new QGridLayout(grpTeng);
    tl->setSpacing(4);
    m_lblTengV = makeValLabel("--.- V",   "#00d4aa");
    m_lblTengI = makeValLabel("--.- mA",  "#00d4aa");
    m_lblTengP = makeValLabel("---.- mW", "#00ffcc");
    m_lblTengE = makeValLabel("-.--- mWh","#00aa88");
    m_barTeng  = new QProgressBar;
    m_barTeng->setRange(0, 100);
    m_barTeng->setValue(0);
    m_barTeng->setTextVisible(false);
    m_barTeng->setStyleSheet("QProgressBar::chunk{background:#00d4aa;}");
    m_lblTengPct = new QLabel("0%");
    m_lblTengPct->setStyleSheet("color:#00d4aa;font-size:11px;font-weight:bold;");
    tl->addWidget(new QLabel("电压"), 0, 0); tl->addWidget(m_lblTengV, 0, 1);
    tl->addWidget(new QLabel("电流"), 1, 0); tl->addWidget(m_lblTengI, 1, 1);
    tl->addWidget(new QLabel("功率"), 2, 0); tl->addWidget(m_lblTengP, 2, 1);
    tl->addWidget(new QLabel("累积"), 3, 0); tl->addWidget(m_lblTengE, 3, 1);
    tl->addWidget(new QLabel("占比"), 4, 0); tl->addWidget(m_lblTengPct, 4, 1);
    tl->addWidget(m_barTeng, 5, 0, 1, 2);

    // ── EMG ──
    auto *grpEmg = new QGroupBox("EMG  电磁发电机");
    auto *el = new QGridLayout(grpEmg);
    el->setSpacing(4);
    m_lblEmgV = makeValLabel("--.- V",   "#f59e0b");
    m_lblEmgI = makeValLabel("--.- mA",  "#f59e0b");
    m_lblEmgP = makeValLabel("---.- mW", "#fbbf24");
    m_lblEmgE = makeValLabel("-.--- mWh","#d97706");
    m_barEmg  = new QProgressBar;
    m_barEmg->setRange(0, 100);
    m_barEmg->setValue(0);
    m_barEmg->setTextVisible(false);
    m_barEmg->setStyleSheet("QProgressBar::chunk{background:#f59e0b;}");
    m_lblEmgPct = new QLabel("0%");
    m_lblEmgPct->setStyleSheet("color:#f59e0b;font-size:11px;font-weight:bold;");
    el->addWidget(new QLabel("电压"), 0, 0); el->addWidget(m_lblEmgV, 0, 1);
    el->addWidget(new QLabel("电流"), 1, 0); el->addWidget(m_lblEmgI, 1, 1);
    el->addWidget(new QLabel("功率"), 2, 0); el->addWidget(m_lblEmgP, 2, 1);
    el->addWidget(new QLabel("累积"), 3, 0); el->addWidget(m_lblEmgE, 3, 1);
    el->addWidget(new QLabel("占比"), 4, 0); el->addWidget(m_lblEmgPct, 4, 1);
    el->addWidget(m_barEmg, 5, 0, 1, 2);

    // ── 总功率 ──
    auto *grpTot = new QGroupBox("TOTAL OUTPUT");
    auto *ttl = new QVBoxLayout(grpTot);
    m_lblTotalP = new QLabel("---.- mW");
    m_lblTotalP->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_lblTotalP->setStyleSheet(
        "color:#e879f9;background:#060c18;border:1px solid #3a1a4a;"
        "border-radius:3px;padding:5px 8px;"
        "font-family:'Consolas','Courier New',monospace;"
        "font-size:22px;font-weight:bold;");
    ttl->addWidget(m_lblTotalP);

    vl->addWidget(grpPort);
    vl->addWidget(grpWind);
    vl->addWidget(grpTeng);
    vl->addWidget(grpEmg);
    vl->addWidget(grpTot);
    vl->addStretch();

    connect(m_btnConnect, &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(m_btnRefresh, &QPushButton::clicked, this, &MainWindow::refreshPortList);
    return w;
}

// ─────────────────────────────────────────────────────────────
//  右侧日志面板
// ─────────────────────────────────────────────────────────────
QWidget *MainWindow::buildRightPanel()
{
    QWidget *w = new QWidget;
    w->setMinimumWidth(260);
    auto *vl = new QVBoxLayout(w);
    vl->setSpacing(5);
    vl->setContentsMargins(4, 0, 0, 0);

    auto *grpData = new QGroupBox("DATA LOG  (解析帧)");
    auto *dl = new QVBoxLayout(grpData);
    m_logData = new QTextEdit;
    m_logData->setReadOnly(true);
    m_logData->document()->setMaximumBlockCount(600);
    dl->addWidget(m_logData);

    auto *grpRaw = new QGroupBox("RAW HEX  (原始字节)");
    auto *rl = new QVBoxLayout(grpRaw);
    m_logRaw = new QTextEdit;
    m_logRaw->setReadOnly(true);
    m_logRaw->document()->setMaximumBlockCount(200);
    m_logRaw->setStyleSheet(
        "QTextEdit{color:#1a7a40;font-size:10px;background:#060c18;"
        "border:1px solid #1e2d4a;}");
    rl->addWidget(m_logRaw);

    auto *btnRow = new QHBoxLayout;
    m_btnClearLog = new QPushButton("清空日志");
    m_btnExport   = new QPushButton("导出 CSV");
    m_btnExport->setStyleSheet(
        "QPushButton{color:#3de87a;border-color:#1a5c30;}"
        "QPushButton:hover{background:#0e3820;}");
    btnRow->addWidget(m_btnClearLog);
    btnRow->addWidget(m_btnExport);

    vl->addWidget(grpData, 3);
    vl->addWidget(grpRaw,  1);
    vl->addLayout(btnRow);

    connect(m_btnClearLog, &QPushButton::clicked, this, &MainWindow::onClearLogClicked);
    connect(m_btnExport,   &QPushButton::clicked, this, &MainWindow::onExportClicked);
    return w;
}

// ─────────────────────────────────────────────────────────────
//  图表初始化
// ─────────────────────────────────────────────────────────────
void MainWindow::initCharts()
{
    // ── 功率图 ──
    m_serTeng  = new QLineSeries; m_serTeng->setName("TENG");
    m_serEmg   = new QLineSeries; m_serEmg->setName("EMG");
    m_serTotal = new QLineSeries; m_serTotal->setName("Total");
    m_serTeng->setPen (QPen(QColor("#00d4aa"), 2));
    m_serEmg->setPen  (QPen(QColor("#f59e0b"), 2));
    m_serTotal->setPen(QPen(QColor("#e879f9"), 2));

    auto *chartP = new QChart;
    chartP->setBackgroundBrush(QColor("#0a0e1a"));
    chartP->setPlotAreaBackgroundBrush(QColor("#060c18"));
    chartP->setPlotAreaBackgroundVisible(true);
    chartP->legend()->setLabelColor(QColor("#8ab4d4"));
    chartP->legend()->setBackgroundVisible(false);
    chartP->setTitle("功率趋势  (mW)");
    chartP->setTitleBrush(QColor("#4a7fa0"));
    chartP->addSeries(m_serTeng);
    chartP->addSeries(m_serEmg);
    chartP->addSeries(m_serTotal);

    m_axisXPower = new QValueAxis; m_axisYPower = new QValueAxis;
    auto styleAxis = [](QValueAxis *ax, const QString &title) {
        ax->setLabelsColor(QColor("#4a7fa0"));
        ax->setGridLineColor(QColor("#1e2d4a"));
        ax->setLinePenColor(QColor("#1e2d4a"));
        ax->setTitleBrush(QColor("#4a7fa0"));
        ax->setTitleText(title);
    };
    styleAxis(m_axisXPower, "样本");
    styleAxis(m_axisYPower, "mW");
    m_axisXPower->setRange(0, CHART_MAX_POINTS);
    m_axisXPower->setLabelFormat("%d");
    m_axisYPower->setRange(0, 200);
    m_axisYPower->setLabelFormat("%.0f");

    chartP->addAxis(m_axisXPower, Qt::AlignBottom);
    chartP->addAxis(m_axisYPower, Qt::AlignLeft);
    for (auto *s : {m_serTeng, m_serEmg, m_serTotal}) {
        s->attachAxis(m_axisXPower);
        s->attachAxis(m_axisYPower);
    }

    m_chartViewPower = new QChartView(chartP);
    m_chartViewPower->setRenderHint(QPainter::Antialiasing);

    // ── 风速图 ──
    m_serWind = new QLineSeries; m_serWind->setName("Wind Speed");
    m_serWind->setPen(QPen(QColor("#60a5fa"), 2));

    auto *chartW = new QChart;
    chartW->setBackgroundBrush(QColor("#0a0e1a"));
    chartW->setPlotAreaBackgroundBrush(QColor("#060c18"));
    chartW->setPlotAreaBackgroundVisible(true);
    chartW->legend()->setLabelColor(QColor("#8ab4d4"));
    chartW->legend()->setBackgroundVisible(false);
    chartW->setTitle("风速趋势  (m/s)");
    chartW->setTitleBrush(QColor("#4a7fa0"));
    chartW->addSeries(m_serWind);

    m_axisXWind = new QValueAxis; m_axisYWind = new QValueAxis;
    styleAxis(m_axisXWind, "样本");
    styleAxis(m_axisYWind, "m/s");
    m_axisXWind->setRange(0, CHART_MAX_POINTS);
    m_axisXWind->setLabelFormat("%d");
    m_axisYWind->setRange(0, 15);
    m_axisYWind->setLabelFormat("%.1f");

    chartW->addAxis(m_axisXWind, Qt::AlignBottom);
    chartW->addAxis(m_axisYWind, Qt::AlignLeft);
    m_serWind->attachAxis(m_axisXWind);
    m_serWind->attachAxis(m_axisYWind);

    m_chartViewWind = new QChartView(chartW);
    m_chartViewWind->setRenderHint(QPainter::Antialiasing);
}

void MainWindow::appendChartData(const DataFrame &f)
{
    qreal t = static_cast<qreal>(m_frameCnt);
    m_serTeng->append(t, f.tengPower);
    m_serEmg->append(t,  f.emgPower);
    m_serTotal->append(t,f.totalPower);
    m_serWind->append(t, f.windSpeed);

    if (m_serTeng->count() > CHART_MAX_POINTS) {
        m_serTeng->remove(0); m_serEmg->remove(0);
        m_serTotal->remove(0); m_serWind->remove(0);
    }

    float maxP = qMax({f.tengPower, f.emgPower, f.totalPower, 10.0f});
    m_axisYPower->setMax(static_cast<qreal>(maxP * 1.25f));
    m_axisXPower->setRange(qMax(0.0, t - CHART_MAX_POINTS), t);
    m_axisXWind->setRange (qMax(0.0, t - CHART_MAX_POINTS), t);
}

// ─────────────────────────────────────────────────────────────
//  主布局
// ─────────────────────────────────────────────────────────────
void MainWindow::buildUI()
{
    // 工具栏
    auto *tb = addToolBar("Main");
    tb->setMovable(false);
    auto addTbLabel = [&](const QString &t) {
        auto *l = new QLabel(t);
        l->setStyleSheet("color:#4a7fa0;font-size:12px;padding:0 8px;");
        tb->addWidget(l);
    };
    tb->addWidget([]{ auto*l=new QLabel("  NanoPower Monitor  ");
        l->setStyleSheet("color:#6090b0;font-size:13px;font-weight:bold;");
        return l; }());
    tb->addSeparator();
    m_lblFrameCnt = new QLabel("帧: 0");
    m_lblCrcErr   = new QLabel("CRC错: 0");
    m_lblFrameCnt->setStyleSheet("color:#4a7fa0;font-size:12px;padding:0 8px;");
    m_lblCrcErr->setStyleSheet("color:#4a7fa0;font-size:12px;padding:0 8px;");
    tb->addWidget(m_lblFrameCnt);
    tb->addWidget(m_lblCrcErr);

    // 中心窗口
    QWidget *central = new QWidget(this);
    setCentralWidget(central);
    auto *rootH = new QHBoxLayout(central);
    rootH->setSpacing(6);
    rootH->setContentsMargins(6, 6, 6, 6);

    // 左侧面板
    rootH->addWidget(buildLeftPanel());

    // 中央图表 (竖向分割)
    auto *splitter = new QSplitter(Qt::Vertical);
    splitter->setHandleWidth(5);
    splitter->addWidget(m_chartViewPower);
    splitter->addWidget(m_chartViewWind);
    splitter->setSizes({340, 150});
    rootH->addWidget(splitter, 3);

    // 右侧日志
    rootH->addWidget(buildRightPanel(), 1);
}

// ─────────────────────────────────────────────────────────────
//  槽函数
// ─────────────────────────────────────────────────────────────
void MainWindow::refreshPortList()
{
    m_cbPort->clear();
    const auto ports = QSerialPortInfo::availablePorts();
    for (const auto &info : ports)
        m_cbPort->addItem(info.portName() + "  " + info.description(),
                          info.portName());
    if (m_cbPort->count() == 0)
        m_cbPort->addItem("(无可用端口)");
}

void MainWindow::onConnectClicked()
{
    if (!m_connected) {
        QString port = m_cbPort->currentData().toString();
        if (port.isEmpty())
            port = m_cbPort->currentText().split(' ').first();
        int baud = m_cbBaud->currentText().toInt();
        QMetaObject::invokeMethod(m_worker, "openPort",
            Q_ARG(QString, port), Q_ARG(int, baud));
    } else {
        QMetaObject::invokeMethod(m_worker, "closePort");
    }
}

void MainWindow::onPortOpened(bool ok, const QString &msg)
{
    if (ok) {
        m_connected = true;
        m_btnConnect->setText("■  断开");
        m_btnConnect->setStyleSheet(
            "QPushButton{background:#2a0a10;border-color:#5c1a20;color:#e8503d;font-weight:bold;}"
            "QPushButton:hover{background:#3a0e16;}");
        statusBar()->showMessage("已连接: " + msg);
        m_logData->append("<span style='color:#3de87a'>[OPEN] " + msg + "</span>");
    } else {
        statusBar()->showMessage("连接失败: " + msg);
        m_logData->append("<span style='color:#e8503d'>[ERR] " + msg + "</span>");
    }
}

void MainWindow::onPortClosed()
{
    m_connected = false;
    m_btnConnect->setText("▶  连接");
    m_btnConnect->setStyleSheet(
        "QPushButton#btnConnect{background:#0a2a18;border-color:#1a5c30;color:#3de87a;font-weight:bold;}"
        "QPushButton#btnConnect:hover{background:#0e3820;}");
    statusBar()->showMessage("串口已关闭");
    m_logData->append("<span style='color:#f59e0b'>[CLOSED] 串口已断开</span>");
}

void MainWindow::onSerialError(const QString &msg)
{
    statusBar()->showMessage("串口错误: " + msg);
    m_logData->append("<span style='color:#e8503d'>[ERR] " + msg + "</span>");
}

void MainWindow::updateModeLabel(WorkMode mode)
{
    struct ModeInfo { const char *text, *bg, *fg; } info[] = {
        {"◆  TENG 主导  (低风速 <3m/s)", "#0a2a18", "#3de87a"},
        {"◆  TENG + EMG 协同  (3~7m/s)", "#0a1a2e", "#60a5fa"},
        {"◆  EMG 主导  (高风速 >7m/s)",  "#2a1a08", "#f59e0b"},
    };
    auto &i = info[static_cast<int>(mode)];
    m_lblMode->setText(i.text);
    m_lblMode->setStyleSheet(
        QString("font-size:11px;font-weight:bold;letter-spacing:1px;padding:5px;"
                "border-radius:4px;background:%1;color:%2;").arg(i.bg).arg(i.fg));
}

void MainWindow::onFrameReceived(const DataFrame &f)
{
    m_frameCnt++;
    m_history.append(f);
    if (m_history.size() > 10000) m_history.removeFirst();

    // 数值面板
    m_lblWind->setText(QString("%1 m/s").arg(f.windSpeed,  5, 'f', 1));
    updateModeLabel(f.mode);

    m_lblTengV->setText(QString("%1 V"  ).arg(f.tengVoltage, 5, 'f', 2));
    m_lblTengI->setText(QString("%1 mA" ).arg(f.tengCurrent, 5, 'f', 1));
    m_lblTengP->setText(QString("%1 mW" ).arg(f.tengPower,   6, 'f', 1));
    m_lblTengE->setText(QString("%1 mWh").arg(f.tengEnergy,  6, 'f', 3));

    m_lblEmgV->setText(QString("%1 V"  ).arg(f.emgVoltage,  5, 'f', 2));
    m_lblEmgI->setText(QString("%1 mA" ).arg(f.emgCurrent,  5, 'f', 1));
    m_lblEmgP->setText(QString("%1 mW" ).arg(f.emgPower,    6, 'f', 1));
    m_lblEmgE->setText(QString("%1 mWh").arg(f.emgEnergy,   6, 'f', 3));

    m_lblTotalP->setText(QString("%1 mW").arg(f.totalPower, 7, 'f', 1));

    int tPct = (f.totalPower > 0.1f)
               ? qRound(f.tengPower / f.totalPower * 100.0f) : 0;
    int ePct = 100 - tPct;
    m_barTeng->setValue(tPct);  m_lblTengPct->setText(QString("%1%").arg(tPct));
    m_barEmg->setValue(ePct);   m_lblEmgPct->setText(QString("%1%").arg(ePct));

    m_lblFrameCnt->setText(QString("帧: %1").arg(m_frameCnt));

    // 图表
    appendChartData(f);

    // 数据日志 (彩色 HTML)
    static const char *modeColor[] = {"#00d4aa","#60a5fa","#f59e0b"};
    static const char *modeText[]  = {"TENG","SYNC","EMG"};
    int mi = static_cast<int>(f.mode);
    QString line = QString(
        "<span style='color:#3a5a7a'>[%1]</span> "
        "seq=<b style='color:#aaa'>%2</b>  "
        "wind=<span style='color:#60a5fa'>%3 m/s</span>  "
        "mode=<span style='color:%4'><b>%5</b></span>  "
        "TENG=<span style='color:#00d4aa'>%6 mW</span>  "
        "EMG=<span style='color:#f59e0b'>%7 mW</span>  "
        "tot=<span style='color:#e879f9'>%8 mW</span>")
        .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz"))
        .arg(f.seq)
        .arg(f.windSpeed,  0, 'f', 1)
        .arg(modeColor[mi])
        .arg(modeText[mi])
        .arg(f.tengPower,  0, 'f', 1)
        .arg(f.emgPower,   0, 'f', 1)
        .arg(f.totalPower, 0, 'f', 1);
    m_logData->append(line);
    m_logData->verticalScrollBar()->setValue(
        m_logData->verticalScrollBar()->maximum());
}

void MainWindow::onRawData(const QByteArray &hex)
{
    m_logRaw->append(
        QString("<span style='color:#2a4a60'>%1 </span>"
                "<span style='color:#1a7a40'>%2</span>")
        .arg(QDateTime::currentDateTime().toString("hh:mm:ss"))
        .arg(QString::fromLatin1(hex)));
    m_logRaw->verticalScrollBar()->setValue(
        m_logRaw->verticalScrollBar()->maximum());
}

void MainWindow::onClearLogClicked()
{
    m_logData->clear();
    m_logRaw->clear();
}

void MainWindow::onExportClicked()
{
    if (m_history.isEmpty()) {
        QMessageBox::information(this, "导出", "暂无数据");
        return;
    }
    QString path = QFileDialog::getSaveFileName(
        this, "导出数据",
        "nano_power_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".csv",
        "CSV Files (*.csv)");
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "导出失败", file.errorString());
        return;
    }
    QTextStream ts(&file);
    ts << "seq,windSpeed_ms,tengV_V,tengI_mA,tengP_mW,"
          "emgV_V,emgI_mA,emgP_mW,totalP_mW,mode,tengE_mWh,emgE_mWh\n";
    for (const auto &d : m_history) {
        ts << d.seq         << ","
           << d.windSpeed   << "," << d.tengVoltage << "," << d.tengCurrent << ","
           << d.tengPower   << "," << d.emgVoltage  << "," << d.emgCurrent  << ","
           << d.emgPower    << "," << d.totalPower  << "," << (int)d.mode   << ","
           << d.tengEnergy  << "," << d.emgEnergy   << "\n";
    }
    file.close();
    statusBar()->showMessage("已导出: " + path);
}
