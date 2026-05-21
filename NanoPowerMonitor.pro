QT += core gui widgets serialport charts

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG  += c++17
TARGET   = NanoPowerMonitor
TEMPLATE = app

SOURCES += \
    main.cpp           \
    mainwindow.cpp     \
    serialworker.cpp   \
    protocol.cpp

HEADERS += \
    mainwindow.h       \
    serialworker.h     \
    protocol.h

DESTDIR     = $$PWD/bin
OBJECTS_DIR = $$PWD/build/.obj
MOC_DIR     = $$PWD/build/.moc
RCC_DIR     = $$PWD/build/.rcc

win32: CONFIG += windows
