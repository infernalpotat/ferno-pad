#include "window.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QFileDialog>
#include <QFontDialog>
#include <QInputDialog>
#include <QMenuBar>
#include <QPageSetupDialog>
#include <QPrintDialog>
#include <QStatusBar>
#include <QTextBlock>

void Window::menus() {
    commands->setObjectName("commands");
    commands->setNativeMenuBar(false);
    auto *file = commands->addMenu(QCoreApplication::translate("Window", "&File"));
    auto *create =
        file->addAction(QCoreApplication::translate("Window", "New tab"), this, &Window::newTab);
    create->setShortcuts({QKeySequence("Ctrl+T"), QKeySequence("Ctrl+N")});
    file->addAction(
        QCoreApplication::translate("Window", "Open…"), QKeySequence::Open, this, [this] {
            auto names = QFileDialog::getOpenFileNames(
                this, QCoreApplication::translate("Window", "Open documents"), {},
                QCoreApplication::translate(
                    "Window",
                    "All files (*);;Text files (*.txt);;Markdown files (*.md *.markdown)"));
            for (const auto &name : names)
                openFile(name);
        });
    recent = file->addMenu(QCoreApplication::translate("Window", "Open recent"));
    connect(recent, &QMenu::aboutToShow, this, [this] {
        recent->clear();
        for (auto path : history) {
            auto label = path;
            recent->addAction(label.replace("&", "&&"), this, [this, path] { openFile(path); });
        }
        if (history.isEmpty())
            recent->addAction(QCoreApplication::translate("Window", "No recent files"))
                ->setEnabled(false);
    });
    file->addAction(QCoreApplication::translate("Window", "Save"), QKeySequence::Save, this,
                    [this] {
                        if (session.isDraft(current()->path()))
                            saveAs();
                        else
                            current()->flush(true);
                    });
    file->addAction(QCoreApplication::translate("Window", "Save as…"), QKeySequence("Ctrl+Shift+S"),
                    this, &Window::saveAs);
    file->addAction(QCoreApplication::translate("Window", "Save all"), QKeySequence("Ctrl+Alt+S"),
                    this, [this] { saveAll(true); });
    file->addAction(QCoreApplication::translate("Window", "Open pre-edit copy"), this,
                    &Window::recover);
    file->addSeparator();
    file->addAction(QCoreApplication::translate("Window", "Page setup…"), this,
                    [this] { printDocument(true); });
    file->addAction(QCoreApplication::translate("Window", "Print…"), QKeySequence::Print, this,
                    [this] { printDocument(false); });
    file->addSeparator();
    file->addAction(QCoreApplication::translate("Window", "Close tab"), QKeySequence("Ctrl+W"),
                    this, [this] { closeTab(tabs->currentIndex()); });
    file->addAction(QCoreApplication::translate("Window", "Quit"), QKeySequence::Quit, this,
                    &QWidget::close);

    auto *edit = commands->addMenu(QCoreApplication::translate("Window", "&Edit"));
    editing->setExclusive(false);
    auto action = [this, edit](QString label, QKeySequence key, auto method) {
        return editing->addAction(
            edit->addAction(label, key, this, [this, method] { (current()->*method)(); }));
    };
    action(QCoreApplication::translate("Window", "Undo"), QKeySequence::Undo,
           &QPlainTextEdit::undo);
    action(QCoreApplication::translate("Window", "Redo"), QKeySequence::Redo, &QPlainTextEdit::redo)
        ->setShortcuts({QKeySequence("Ctrl+Y"), QKeySequence("Ctrl+Shift+Z")});
    edit->addSeparator();
    action(QCoreApplication::translate("Window", "Cut"), QKeySequence::Cut, &QPlainTextEdit::cut);
    edit->addAction(QCoreApplication::translate("Window", "Copy"), QKeySequence::Copy, this,
                    [this] { current()->markdown ? preview->copy() : current()->copy(); });
    action(QCoreApplication::translate("Window", "Paste"), QKeySequence::Paste,
           &QPlainTextEdit::paste);
    editing->addAction(edit->addAction(QCoreApplication::translate("Window", "Delete"),
                                       QKeySequence::Delete, this,
                                       [this] { current()->textCursor().deleteChar(); }));
    edit->addAction(
        QCoreApplication::translate("Window", "Select all"), QKeySequence::SelectAll, this,
        [this] { current()->markdown ? preview->selectAll() : current()->selectAll(); });
    edit->addSeparator();
    edit->addAction(QCoreApplication::translate("Window", "Find…"), QKeySequence::Find, this,
                    [this] {
                        editSource();
                        search->reveal(false);
                    });
    edit->addAction(QCoreApplication::translate("Window", "Find next"), QKeySequence("F3"), this,
                    [this] {
                        editSource();
                        search->find(false);
                    });
    edit->addAction(QCoreApplication::translate("Window", "Find previous"),
                    QKeySequence("Shift+F3"), this, [this] {
                        editSource();
                        search->find(true);
                    });
    edit->addAction(QCoreApplication::translate("Window", "Replace…"), QKeySequence("Ctrl+H"), this,
                    [this] {
                        editSource();
                        search->reveal(true);
                    });
    edit->addAction(
        QCoreApplication::translate("Window", "Go to line…"), QKeySequence("Ctrl+G"), this, [this] {
            editSource();
            auto *page = current();
            bool accepted = false;
            const int line = QInputDialog::getInt(
                this, QCoreApplication::translate("Window", "Go to line"),
                QCoreApplication::translate("Window", "Line number"),
                page->textCursor().blockNumber() + 1, 1, page->blockCount(), 1, &accepted);
            if (accepted)
                page->setTextCursor(QTextCursor(page->document()->findBlockByNumber(line - 1)));
        });
    editing->addAction(edit->addAction(
        QCoreApplication::translate("Window", "Time and date"), QKeySequence("F5"), this, [this] {
            current()->insertPlainText(
                QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat));
        }));

    auto *view = commands->addMenu(QCoreApplication::translate("Window", "&View"));
    themeMenu(view);
    auto *wrap =
        view->addAction(QCoreApplication::translate("Window", "Word wrap"), QKeySequence("Alt+Z"),
                        this, [this] { preferences(session.theme, !session.wrap, session.fonts); });
    wrap->setCheckable(true);
    connect(view, &QMenu::aboutToShow, this, [this, wrap] { wrap->setChecked(session.wrap); });
    view->addAction(QCoreApplication::translate("Window", "Document font…"), this, [this] {
        bool ok = false;
        auto font = QFontDialog::getFont(&ok, current()->baseFont, this,
                                         QCoreApplication::translate("Window", "Document font"));
        if (!ok)
            return;
        auto fonts = session.fonts;
        fonts.insert(current()->path(), font.toString());
        preferences(session.theme, session.wrap, fonts);
    });
    view->addSeparator();
    view->addAction(QCoreApplication::translate("Window", "Zoom in"), this,
                    [this] { changeZoom(current()->zoom + 10); })
        ->setShortcuts({QKeySequence("Ctrl++"), QKeySequence("Ctrl+=")});
    view->addAction(QCoreApplication::translate("Window", "Zoom out"), QKeySequence("Ctrl+-"), this,
                    [this] { changeZoom(current()->zoom - 10); });
    view->addAction(QCoreApplication::translate("Window", "Reset zoom"), QKeySequence("Ctrl+0"),
                    this, [this] { changeZoom(100); });
    auto *statusAction = view->addAction(QCoreApplication::translate("Window", "Status bar"));
    statusAction->setCheckable(true);
    statusAction->setChecked(true);
    connect(statusAction, &QAction::toggled, statusBar(), &QWidget::setVisible);
}
void Window::changeZoom(int value) {
    current()->zoom = qBound(30, value, 500);
    current()->applyFont();
    if (current()->markdown)
        preview->document()->setDefaultFont(current()->font());
    refresh();
}
void Window::preferences(const QString &theme, bool wrap, const QMap<QString, QString> &fonts) {
    try {
        session.savePreferences(theme, fonts, wrap);
    } catch (const Problem &e) {
        report(QCoreApplication::translate("Window", "Preferences not saved. %1").arg(e.message));
        return;
    }
    for (int i = 0; i < tabs->count(); i++) {
        auto *page = at(i);
        page->setLineWrapMode(wrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
        if (fonts.contains(page->path())) {
            QFont font;
            if (font.fromString(fonts.value(page->path()))) {
                page->baseFont = font;
                page->applyFont();
            }
        }
    }
    if (current() && current()->markdown)
        preview->document()->setDefaultFont(current()->font());
}
void Window::printDocument(bool setup) {
    if (!printer)
        printer = std::make_unique<QPrinter>(QPrinter::HighResolution);
    if (setup) {
        QPageSetupDialog(printer.get(), this).exec();
        return;
    }
    QPrintDialog dialog(printer.get(), this);
    if (dialog.exec() == QDialog::Accepted)
        current()->markdown ? preview->print(printer.get()) : current()->print(printer.get());
}
