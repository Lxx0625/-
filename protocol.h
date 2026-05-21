#pragma once
#include <QtGlobal>
#include <QByteArray>

#define FRAME_LEN   32
#define FRAME_HEAD0 0xAA
#define FRAME_HEAD1 0x55
#define FRAME_TYPE  0x01

enum WorkMode { MODE_TENG = 0, MODE_SYNC = 1, MODE_EMG = 2 };

struct DataFrame {
    quint8   seq;
    float    windSpeed;
    float    tengVoltage;
    float    tengCurrent;
    float    tengPower;
    float    emgVoltage;
    float    emgCurrent;
    float    emgPower;
    float    totalPower;
    WorkMode mode;
    float    tengEnergy;
    float    emgEnergy;
};

class Protocol {
public:
    static bool parse(const QByteArray &raw, DataFrame &out);
};
