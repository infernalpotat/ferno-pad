#include "window.h"
#include <QApplication>
#include <QMessageBox>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Linux Notepad");
    app.setApplicationVersion(QStringLiteral(NOTEPAD_VERSION));
    app.setDesktopFileName("local.notepad.Editor");
    try {
        Window window(Locations::desktop());
        for (const auto &name : app.arguments().mid(1))
            window.openFile(name);
        window.show();
        return app.exec();
    } catch (const Problem &e) {
        QMessageBox error(QMessageBox::Critical, QObject::tr("Could not start Notepad"), e.message,
                          QMessageBox::Ok);
        error.setTextFormat(Qt::PlainText);
        error.exec();
        return 1;
    }
}
