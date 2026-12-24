CONFIG += c++20 warn_on
CONFIG -= app_bundle
INCLUDEPATH += $$PWD/src
HEADERS += $$files($$PWD/src/*.h)
SOURCES += $$files($$PWD/src/*.cpp)
QT += widgets printsupport
icon.files = $$PWD/packaging/local.notepad.Editor.png
icon.base = $$PWD/packaging
icon.prefix = /
RESOURCES += icon
QMAKE_CXXFLAGS += -Wextra -Wpedantic -Werror
coverage {
    QMAKE_CXXFLAGS += -isystem $$[QT_INSTALL_HEADERS] -isystem $$[QT_INSTALL_HEADERS]/QtCore -isystem $$[QT_INSTALL_HEADERS]/QtGui -isystem $$[QT_INSTALL_HEADERS]/QtWidgets -isystem $$[QT_INSTALL_HEADERS]/QtPrintSupport -isystem $$[QT_INSTALL_HEADERS]/QtTest
    QMAKE_CXXFLAGS += -fprofile-instr-generate -fcoverage-mapping -O0
    QMAKE_LFLAGS += -fprofile-instr-generate
}
