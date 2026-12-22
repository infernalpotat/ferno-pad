include(common.pri)
TARGET = linux-notepad
SOURCES += main.cpp
isEmpty(PREFIX): PREFIX = /usr
target.path = $$PREFIX/bin
desktop.files = packaging/local.notepad.Editor.desktop
desktop.path = $$PREFIX/share/applications
icon.files = packaging/local.notepad.Editor.svg
icon.path = $$PREFIX/share/icons/hicolor/scalable/apps
INSTALLS += target desktop icon
