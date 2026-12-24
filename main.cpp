#include "app_name.h"
#include "window.h"
#include <QApplication>
#include <QIcon>
#include <QMessageBox>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName(editorName);
    app.setApplicationDisplayName(editorName);
    app.setApplicationVersion(QStringLiteral(NOTEPAD_VERSION));
    app.setDesktopFileName("local.notepad.Editor");
    app.setWindowIcon(QIcon(editorIcon));
    try {
        Window window(Locations::desktop());
        for (const auto &name : app.arguments().mid(1))
            window.openFile(name);
        window.show();
        return app.exec();
    } catch (const Problem &e) {
        QMessageBox error(QMessageBox::Critical, QObject::tr("Could not start %1").arg(editorName),
                          e.message, QMessageBox::Ok);
        error.setTextFormat(Qt::PlainText);
        error.exec();
        return 1;
    }
}
