QT += widgets
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = JasonStathamQuotes
TEMPLATE = app

SOURCES += main.cpp mainwindow.cpp quote_delegate.cpp quote_loader.cpp
HEADERS += mainwindow.h quotelabel.h quote_delegate.h quote_loader.h

msvc:QMAKE_CXXFLAGS += /utf-8
