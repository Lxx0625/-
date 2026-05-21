#include "protocol.h"

static quint8 crc8(const quint8 *data, int len)
{
    quint8 crc = 0x00;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++)
            crc = (crc & 0x80) ? ((crc << 1) ^ 0x31) : (crc << 1);
    }
    return crc;
}

static quint16 u16le(const quint8 *p)
{
    return (quint16)p[0] | ((quint16)p[1] << 8);
}

static quint32 u32le(const quint8 *p)
{
    return (quint32)p[0]
         | ((quint32)p[1] <<  8)
         | ((quint32)p[2] << 16)
         | ((quint32)p[3] << 24);
}

bool Protocol::parse(const QByteArray &raw, DataFrame &out)
{
    if (raw.size() < FRAME_LEN) return false;
    const quint8 *d = reinterpret_cast<const quint8 *>(raw.constData());

    if (d[0] != FRAME_HEAD0 || d[1] != FRAME_HEAD1) return false;
    if (d[2] != FRAME_TYPE)                          return false;
    if (crc8(d, 31) != d[31])                        return false;

    out.seq         = d[3];
    out.windSpeed   = u16le(d +  4) / 100.0f;
    out.tengVoltage = u16le(d +  6) / 100.0f;
    out.tengCurrent = u16le(d +  8) /  10.0f;
    out.tengPower   = u16le(d + 10) /  10.0f;
    out.emgVoltage  = u16le(d + 12) / 100.0f;
    out.emgCurrent  = u16le(d + 14) /  10.0f;
    out.emgPower    = u16le(d + 16) /  10.0f;
    out.totalPower  = u16le(d + 18) /  10.0f;
    out.mode        = static_cast<WorkMode>(d[20]);
    out.tengEnergy  = u32le(d + 21) / 1000.0f;
    out.emgEnergy   = u32le(d + 25) / 1000.0f;
    return true;
}
