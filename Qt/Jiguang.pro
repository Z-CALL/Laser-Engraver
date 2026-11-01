#-------------------------------------------------
#
# Project created by QtCreator 2026-08-29T22:46:21
#
#-------------------------------------------------

QT       += core gui serialport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = Jiguang
TEMPLATE = app
CONFIG += c++11

# The following define makes your compiler emit warnings if you use
# any feature of Qt which as been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0


SOURCES += main.cpp\
        widget.cpp \
        serialio.cpp

HEADERS  += widget.h \
        serialio.h

FORMS    += widget.ui

# ---------------------------------------------------------------------------
# uic 产物（ui_*.h）不要落回源码目录。
#
# 内源构建（构建目录 = 源码目录）时 qmake 默认把 ui_widget.h 写回 Qt/ 根，
# 而 Qt5 和 Qt6 生成的版本内容不同、会互相覆盖：
#     Qt5 版写 #include <QtWidgets/QAction>
#     Qt6 版写 #include <QtGui/QAction>      （Qt6 把 QAction 从 QtWidgets 挪到了 QtGui）
# 谁覆盖谁，另一方下次编译就报 "QtWidgets/QAction: No such file or directory"。
#
# 指到构建目录的子目录之后，两个 kit 各生成各的，切版本不用再手工删文件。
UI_DIR = $$OUT_PWD/generated
