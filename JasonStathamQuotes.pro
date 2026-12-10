QT += widgets sql
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = JasonStathamQuotes
TEMPLATE = app

SOURCES += main.cpp mainwindow.cpp quote_delegate.cpp quote_loader.cpp quote_store.cpp
HEADERS += mainwindow.h quotelabel.h quote_delegate.h quote_loader.h quote_store.h

msvc:QMAKE_CXXFLAGS += /utf-8
