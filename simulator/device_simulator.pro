QT += core network
QT -= gui
CONFIG += c++17 console
CONFIG -= app_bundle
TEMPLATE = app
TARGET = device_simulator

SOURCES += \
    main.cpp \
    devicesimulator.cpp

HEADERS += \
    devicesimulator.h

RESOURCES += \
    simulator.qrc

DISTFILES += \
    devices.json
