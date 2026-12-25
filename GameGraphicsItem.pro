#-------------------------------------------------
#
# QtGameGraphicsItem - Qt 2D Game Graphics Component Library
#
#-------------------------------------------------

QT       += core gui widgets
CONFIG   += c++17

TARGET = GameGraphicsItem
TEMPLATE = lib

DEFINES += GAMEGRAPHICSITEM_LIBRARY
DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
        gamegraphicsitem.cpp \
        gamepath.cpp \
        log.cpp \
        math.cpp \
        qgraphicsbackgroundscene.cpp \
        timetool.cpp

HEADERS += \
        gamegraphicsitem.h \
        gamegraphicsitem_global.h \
        gamepath.h \
        log.h \
        mathcustom.h \
        qgraphicsbackgroundscene.h \
        timetool.h

unix {
    target.path = /usr/lib
    INSTALLS += target
}
