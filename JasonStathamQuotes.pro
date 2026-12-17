QT += widgets sql network
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = JasonStathamQuotes
TEMPLATE = app

SOURCES += main.cpp mainwindow.cpp quote_delegate.cpp quote_loader.cpp quote_store.cpp quote_formats.cpp quote_downloader.cpp
HEADERS += mainwindow.h quotelabel.h quote_delegate.h quote_loader.h quote_store.h quote_formats.h quote_downloader.h
SOURCES += udp_dialog.cpp network/udpchat.cpp network/protocol.cpp
HEADERS += udp_dialog.h network/udpchat.h network/protocol.h

msvc:QMAKE_CXXFLAGS += /utf-8
