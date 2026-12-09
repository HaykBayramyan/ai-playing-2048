QT += core gui widgets concurrent testlib
CONFIG += c++17 testcase
TEMPLATE = app
TARGET = review-tests

INCLUDEPATH += ..
SOURCES += \
    review-tests.cpp \
    ../ai2048.cpp \
    ../boardwidget.cpp \
    ../checkpoint.cpp \
    ../game2048.cpp \
    ../mainwindow.cpp \
    ../populationwindow.cpp

HEADERS += \
    ../ai2048.h \
    ../boardwidget.h \
    ../checkpoint.h \
    ../game2048.h \
    ../mainwindow.h \
    ../populationwindow.h
