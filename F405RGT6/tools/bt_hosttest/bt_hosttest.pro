QT += core gui serialport
QT -= widgets
CONFIG += console c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = bt_hosttest
DEFINES += QT_NO_DEBUG_OUTPUT
INCLUDEPATH += stubs ../../Core/Inc ../../../Qt $$OUT_PWD
SOURCES += protocol_test.cpp firmware.c ../../../Qt/serialio.cpp
HEADERS += ../../../Qt/serialio.h
QMAKE_CFLAGS += -std=c99
