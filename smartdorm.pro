QT += core gui widgets sql charts
CONFIG += c++17
TEMPLATE = app
TARGET = smartdorm

SOURCES += \
    main.cpp \
    database.cpp \
    worker.cpp \
    dialogs.cpp \
    mainwindow.cpp

HEADERS += \
    models.h \
    database.h \
    worker.h \
    dialogs.h \
    mainwindow.h
