#pragma once
#include <QMainWindow>
#include <QThread>
#include <QLabel>
#include <QTextEdit>
#include <QPushButton>
#include <QComboBox>
#include <QGroupBox>
#include <QProgressBar>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QChart>
#include "serialworker.h"
#include "protocol.h"

QT_CHARTS_USE_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onConnectClicked();
    void onClearLogClicked();
    void onExportClicked();
    void onFrameReceived(const DataFrame &frame);
    void onRawData(const QByteArray &hex);
    void onPortOpened(bool ok, const QString &msg);
    void onPortClosed();
    void onSerialError(const QString &msg);
    void refreshPortList();

private:
    void buildUI();
    void applyDarkStyle();
    void initCharts();
    void appendChartData(const DataFrame &f);
    void updateModeLabel(WorkMode mode);
    QWidget *buildLeftPanel();
    QWidget *buildRightPanel();

    // 串口线程
    QThread      *m_thread    = nullptr;
    SerialWorker *m_worker    = nullptr;
    bool          m_connected = false;

    // 串口控件
    QComboBox   *m_cbPort;
    QComboBox   *m_cbBaud;
    QPushButton *m_btnConnect;
    QPushButton *m_btnRefresh;
    QPushButton *m_btnExport;
    QPushButton *m_btnClearLog;

    // 数值显示
    QLabel *m_lblWind,  *m_lblMode;
    QLabel *m_lblTengV, *m_lblTengI, *m_lblTengP, *m_lblTengE, *m_lblTengPct;
    QLabel *m_lblEmgV,  *m_lblEmgI,  *m_lblEmgP,  *m_lblEmgE,  *m_lblEmgPct;
    QLabel *m_lblTotalP;
    QProgressBar *m_barTeng, *m_barEmg;

    // 工具栏统计
    QLabel *m_lblFrameCnt, *m_lblCrcErr;

    // 图表
    QChartView  *m_chartViewPower;
    QChartView  *m_chartViewWind;
    QLineSeries *m_serTeng, *m_serEmg, *m_serTotal;
    QLineSeries *m_serWind;
    QValueAxis  *m_axisXPower, *m_axisYPower;
    QValueAxis  *m_axisXWind,  *m_axisYWind;

    // 日志
    QTextEdit *m_logData;
    QTextEdit *m_logRaw;

    // 统计
    quint64 m_frameCnt  = 0;
    quint64 m_crcErrCnt = 0;
    QList<DataFrame> m_history;

    static constexpr int CHART_MAX_POINTS = 120;
};
