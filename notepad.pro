include(common.pri)
TARGET = linux-notepad
VERSION = 0.2.0
DEFINES += NOTEPAD_VERSION=\\\"$$VERSION\\\"
SOURCES += main.cpp
# Recompile the version embedded in main.cpp when the project file changes.
versionedMain.target = main.o
versionedMain.depends = $$relative_path($$_PRO_FILE_, $$OUT_PWD)
QMAKE_EXTRA_TARGETS += versionedMain
isEmpty(PREFIX): PREFIX = /usr
target.path = $$PREFIX/bin
desktop.files = packaging/local.notepad.Editor.desktop
desktop.path = $$PREFIX/share/applications
icon.files = packaging/local.notepad.Editor.svg
icon.path = $$PREFIX/share/icons/hicolor/scalable/apps
INSTALLS += target desktop icon
