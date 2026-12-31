QT += core gui widgets sql charts network
CONFIG += c++17
TEMPLATE = app
TARGET = smartdorm

SOURCES += \
    main.cpp \
    tablemodel.cpp \
    database.cpp \
    worker.cpp \
    dialogs.cpp \
    mainwindow.cpp

HEADERS += \
    models.h \
    tablemodel.h \
    database.h \
    worker.h \
    dialogs.h \
    mainwindow.h
