include(../common.pri)
QT += testlib
TARGET = checks
CONFIG += console
SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$files($$PWD/*.h)
QMAKE_LFLAGS += -Wl,--wrap=fsync,--wrap=fstat,--wrap=flistxattr,--wrap=fchown,--wrap=fchmod,--wrap=read,--wrap=write
