#include "serialworker.h"
#include <QSerialPortInfo>

SerialWorker::SerialWorker(QObject *parent) : QObject(parent) {}

SerialWorker::~SerialWorker() { closePort(); }

void SerialWorker::openPort(const QString &portName, int baudRate)
{
    if (m_port && m_port->isOpen()) {
        emit portOpened(false, "Port already open");
        return;
    }
    m_port = new QSerialPort(this);
    m_port->setPortName(portName);
    m_port->setBaudRate(baudRate);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);

    connect(m_port, &QSerialPort::readyRead,      this, &SerialWorker::onReadyRead);
    connect(m_port, &QSerialPort::errorOccurred,  this, &SerialWorker::onError);

    if (m_port->open(QIODevice::ReadWrite)) {
        m_rxBuf.clear();
        emit portOpened(true,
            QString("Opened %1 @ %2 baud").arg(portName).arg(baudRate));
    } else {
        emit portOpened(false, m_port->errorString());
        m_port->deleteLater();
        m_port = nullptr;
    }
}

void SerialWorker::closePort()
{
    if (m_port) {
        if (m_port->isOpen()) m_port->close();
        m_port->deleteLater();
        m_port = nullptr;
        m_rxBuf.clear();
        emit portClosed();
    }
}

void SerialWorker::onReadyRead()
{
    QByteArray data = m_port->readAll();
    emit rawDataReceived(data.toHex(' ').toUpper());
    m_rxBuf.append(data);
    tryParseFrames();
}

void SerialWorker::tryParseFrames()
{
    while (true) {
        // 搜索帧头 AA 55
        int startIdx = -1;
        for (int i = 0; i < m_rxBuf.size() - 1; i++) {
            if ((quint8)m_rxBuf[i] == 0xAA && (quint8)m_rxBuf[i+1] == 0x55) {
                startIdx = i;
                break;
            }
        }
        if (startIdx < 0) {
            if (m_rxBuf.size() > 1) m_rxBuf = m_rxBuf.right(1);
            break;
        }
        if (startIdx > 0) m_rxBuf.remove(0, startIdx);
        if (m_rxBuf.size() < FRAME_LEN) break;

        QByteArray candidate = m_rxBuf.left(FRAME_LEN);
        DataFrame frame;
        if (Protocol::parse(candidate, frame)) {
            emit frameReceived(frame);
            m_rxBuf.remove(0, FRAME_LEN);
        } else {
            m_rxBuf.remove(0, 1);   // CRC错误, 跳过一字节重新搜索
        }
    }
}

void SerialWorker::onError(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::NoError && m_port)
        emit errorOccurred(m_port->errorString());
}
