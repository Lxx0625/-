#pragma once
#include <QObject>
#include <QThread>
#include <QSerialPort>
#include <QByteArray>
#include "protocol.h"

class SerialWorker : public QObject
{
    Q_OBJECT
public:
    explicit SerialWorker(QObject *parent = nullptr);
    ~SerialWorker();

public slots:
    void openPort(const QString &portName, int baudRate);
    void closePort();

signals:
    void frameReceived(const DataFrame &frame);
    void rawDataReceived(const QByteArray &hex);
    void portOpened(bool ok, const QString &msg);
    void portClosed();
    void errorOccurred(const QString &msg);

private slots:
    void onReadyRead();
    void onError(QSerialPort::SerialPortError error);

private:
    QSerialPort *m_port = nullptr;
    QByteArray   m_rxBuf;
    void tryParseFrames();
};
