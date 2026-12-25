#-------------------------------------------------
#
# QtGameGraphicsItem - Lightweight 2D Game Framework on Qt Graphics View
#
#-------------------------------------------------

QT       += core gui widgets
CONFIG   += c++17

TARGET = GameGraphicsItem
TEMPLATE = lib

DEFINES += GAMEGRAPHICSITEM_LIBRARY
DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
        collider.cpp \
        gamegraphicsitem.cpp \
        gamepath.cpp \
        gamescene.cpp \
        gameview.cpp \
        log.cpp \
        math.cpp \
        qgraphicsbackgroundscene.cpp \
        resourcemanager.cpp \
        timetool.cpp

HEADERS += \
        collider.h \
        gamecomponent.h \
        gamegraphicsitem.h \
        gamegraphicsitem_global.h \
        gamepath.h \
        gamescene.h \
        gameview.h \
        log.h \
        mathcustom.h \
        objectpool.h \
        qgraphicsbackgroundscene.h \
        resourcemanager.h \
        timetool.h

unix {
    target.path = /usr/lib
    INSTALLS += target
}
