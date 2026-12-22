#include "window.h"
#include <QCloseEvent>
#include <QCoreApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <QTabBar>
#include <QTextBlock>
#include <QToolButton>
#include <QVBoxLayout>
Window::Window(Locations locations) : session(std::move(locations)), history(session.recent) {
    resize(980, 680);
    auto *panel = new QWidget;
    setCentralWidget(panel);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    warning->setTextFormat(Qt::PlainText);
    warning->setWordWrap(true);
    warning->setObjectName("warning");
    warning->hide();
    layout->addWidget(warning);
    layout->addWidget(search);
    layout->addWidget(tabs);
    tabs->setMovable(true);
    tabs->setTabsClosable(true);
    tabs->setDocumentMode(true);
    tabs->setElideMode(Qt::ElideMiddle);
    tabs->setAccessibleName(QCoreApplication::translate("Window", "Documents"));
    auto *plus = new QToolButton;
    plus->setText("+");
    plus->setToolTip(QCoreApplication::translate("Window", "New tab (Ctrl+T)"));
    plus->setAccessibleName(QCoreApplication::translate("Window", "New tab"));
    tabs->setCornerWidget(plus);
    connect(plus, &QToolButton::clicked, this, &Window::newTab);
    connect(tabs, &QTabWidget::tabCloseRequested, this, &Window::closeTab);
    connect(tabs, &QTabWidget::currentChanged, this, [this] {
        search->attach(current());
        if (current())
            current()->setFocus();
        refresh();
    });
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(status, 1);
    statusBar()->addPermanentWidget(details);
    menus();
    restore();
    connect(tabs, &QTabWidget::currentChanged, this, [this] { record(); });
    connect(tabs->tabBar(), &QTabBar::tabMoved, this, [this] { record(); });
}
Page *Window::at(int i) const {
    return qobject_cast<Page *>(tabs->widget(i));
}
Page *Window::current() const {
    return at(tabs->currentIndex());
}
Page *Window::existing(const QString &path) const {
    for (int i = 0; i < tabs->count(); i++)
        if (at(i)->path() == path || QFileInfo(at(i)->path()) == QFileInfo(path))
            return at(i);
    return nullptr;
}
void Window::restore() {
    const auto selected = session.active;
    const auto lost = session.orphans();
    for (const auto &path : session.tabs + lost) {
        try {
            if (!session.isDraft(path))
                session.checkDestination(path);
            if (!existing(path))
                add(path);
        } catch (const Problem &e) {
            report(QCoreApplication::translate("Window", "Could not restore %1. %2")
                       .arg(path, e.message));
        }
    }
    if (!lost.isEmpty())
        report(QCoreApplication::translate(
            "Window",
            "Found additional draft files. Review the restored tabs before closing them."));
    if (auto *page = existing(selected))
        tabs->setCurrentWidget(page);
    if (!current())
        add(session.draft());
    restoring = false;
    record();
}
void Window::newTab() {
    try {
        add(session.draft());
        record();
    } catch (const Problem &e) {
        report(e.message);
    }
}
void Window::openFile(const QString &name) {
    try {
        auto path = QFileInfo(name).absoluteFilePath();
        session.checkDestination(path);
        if (auto *other = existing(path))
            tabs->setCurrentWidget(other);
        else
            add(path);
        remember(path);
        record();
    } catch (const Problem &e) {
        report(QCoreApplication::translate("Window", "Could not open %1. %2").arg(name, e.message));
    }
}
void Window::add(const QString &path) {
    const bool draft = session.isDraft(path);
    auto *page = new Page(writer, path, draft ? QString() : session.backup(path));
    page->setWindowTitle(draft
                             ? QCoreApplication::translate("Window", "Untitled %1").arg(++untitled)
                             : QFileInfo(path).fileName());
    if (session.fonts.contains(path)) {
        QFont font;
        if (font.fromString(session.fonts.value(path)))
            page->baseFont = font;
        else
            report(QCoreApplication::translate(
                "Window", "The saved font is unavailable. Using the default."));
        page->applyFont();
    }
    page->setLineWrapMode(session.wrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    connect(page, &Page::saveStateChanged, this, [this, page] {
        if (page->property("failed").toBool() != !page->error().isEmpty()) {
            page->setProperty("failed", !page->error().isEmpty());
            labels();
        }
        refresh();
    });
    connect(page, &Page::cursorPositionChanged, this, &Window::refresh);
    connect(page, &Page::selectionChanged, this, &Window::refresh);
    int i = tabs->addTab(page, page->windowTitle());
    labels();
    tabs->setCurrentIndex(i);
    refresh();
}
void Window::remember(const QString &path) {
    history.removeAll(path);
    history.prepend(path);
    constexpr int recentLimit = 12;
    if (history.size() > recentLimit)
        history.removeLast();
}
bool Window::record(Page *omit) {
    if (restoring)
        return true;
    QStringList order;
    for (int i = 0; i < tabs->count(); i++)
        if (at(i) != omit)
            order << at(i)->path();
    auto active = current() && current() != omit ? current()->path() : order.value(0);
    if (order == session.tabs && active == session.active && history == session.recent)
        return true;
    try {
        session.saveTabs(order, active, history);
        return true;
    } catch (const Problem &e) {
        report(QCoreApplication::translate("Window", "Session not saved. %1").arg(e.message));
        return false;
    }
}
void Window::saveAs() {
    auto path = QFileDialog::getSaveFileName(
        this, QCoreApplication::translate("Window", "Save As"),
        current()->backup().isEmpty() ? QString() : current()->path(),
        QCoreApplication::translate("Window", "Text files (*.txt);;All files (*)"), nullptr,
        QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty())
        return;
    if (path == current()->path()) {
        current()->flush(true);
        return;
    }
    try {
        std::optional<Version> expected;
        if (QFileInfo::exists(path)) {
            expected = readFile(path);
            if (QMessageBox::question(
                    this, QCoreApplication::translate("Window", "Replace file?"),
                    QCoreApplication::translate("Window", "Replace the existing file %1?")
                        .arg(QFileInfo(path).fileName()),
                    QMessageBox::Yes | QMessageBox::Cancel,
                    QMessageBox::Cancel) != QMessageBox::Yes)
                return;
        }
        saveTo(path, expected);
    } catch (const Problem &e) {
        report(e.message);
    }
}
void Window::retireDraft(const QString &path, const Version &expected) {
    try {
        if (readFile(path) == expected && QFile::remove(path))
            return;
    } catch (const Problem &e) {
        statusBar()->showMessage(e.message);
        return;
    }
    statusBar()->showMessage(QCoreApplication::translate(
        "Window",
        "Private draft changed or could not be removed. It will be restored on restart."));
}
bool Window::saveTo(const QString &path, const std::optional<Version> &expected) {
    auto *page = current();
    auto old = page->path();
    page->flush();
    auto saved = page->lastSaved();
    try {
        session.checkDestination(path);
        if (existing(path))
            throw Problem{QCoreApplication::translate(
                "Window", "A tab already uses this file. Choose another destination.")};
        page->saveAs(path, expected, session.backup(path));
    } catch (const Problem &e) {
        report(e.message);
        return false;
    }
    page->setWindowTitle(QFileInfo(path).fileName());
    remember(path);
    labels();
    refresh();
    if (!record())
        return false;
    auto fonts = session.fonts;
    fonts.insert(path, page->baseFont.toString());
    if (session.isDraft(old)) {
        fonts.remove(old);
        retireDraft(old, saved);
    }
    preferences(session.theme, session.wrap, fonts);
    return true;
}
void Window::recover() {
    try {
        const auto path = current()->backup();
        if (path.isEmpty() || !QFileInfo::exists(path))
            throw Problem{
                QCoreApplication::translate("Window", "There is no pre-edit copy for this tab.")};
        auto bytes = readFile(path).bytes;
        decode(bytes);
        add(session.draft(bytes));
        record();
    } catch (const Problem &e) {
        report(e.message);
    }
}
bool Window::saveAll(bool retry) {
    Page *failed = nullptr;
    for (int i = 0; i < tabs->count(); i++)
        if (!at(i)->flush(retry))
            failed = at(i);
    if (failed)
        tabs->setCurrentWidget(failed);
    refresh();
    return !failed;
}
void Window::closeTab(int index) {
    auto *page = at(index);
    if (!page->flush()) {
        tabs->setCurrentWidget(page);
        return;
    }
    const bool draft = session.isDraft(page->path());
    if (draft && !page->document()->isEmpty()) {
        auto answer = QMessageBox::warning(
            this, QCoreApplication::translate("Window", "Close draft"),
            QCoreApplication::translate(
                "Window", "Save this draft as a file or discard its text permanently?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer == QMessageBox::Cancel)
            return;
        if (answer == QMessageBox::Save) {
            tabs->setCurrentWidget(page);
            saveAs();
            if (session.isDraft(page->path()))
                return;
        }
    }
    if (!record(page))
        return;
    if (session.isDraft(page->path()))
        retireDraft(page->path(), page->lastSaved());
    else if (QFileInfo::exists(page->backup()) && !QFile::remove(page->backup()))
        report(QCoreApplication::translate("Window", "The private copy could not be removed."));
    tabs->removeTab(index);
    labels();
    page->deleteLater();
    if (!current())
        newTab();
    if (!current())
        close();
}
void Window::closeEvent(QCloseEvent *event) {
    if (!saveAll(false) || !record())
        event->ignore();
    else
        event->accept();
}
void Window::report(const QString &message) {
    QMessageBox dialog(QMessageBox::Warning, QCoreApplication::translate("Window", "Notepad"),
                       message, QMessageBox::Ok, this);
    dialog.setTextFormat(Qt::PlainText);
    dialog.exec();
}
void Window::labels() {
    QHash<QString, int> counts;
    for (int i = 0; i < tabs->count(); i++)
        ++counts[at(i)->windowTitle()];
    for (int i = 0; i < tabs->count(); i++) {
        auto *p = at(i);
        QString label = p->windowTitle();
        if (!p->backup().isEmpty() && counts.value(label) > 1)
            label += " — " + QFileInfo(p->path()).absolutePath();
        if (!p->error().isEmpty())
            label.prepend("! ");
        tabs->setTabText(i, label.replace("&", "&&"));
        tabs->setTabToolTip(i, p->backup().isEmpty()
                                   ? QCoreApplication::translate("Window", "Private draft")
                                   : p->path().toHtmlEscaped());
    }
}
void Window::refresh() {
    auto *page = current();
    if (!page)
        return;
    setWindowTitle(page->windowTitle() + QCoreApplication::translate("Window", " — Notepad"));
    warning->setVisible(!page->error().isEmpty());
    warning->setText(QCoreApplication::translate("Window", "Not saved. %1").arg(page->error()));
    auto cursor = page->textCursor();
    const QString state =
        !page->error().isEmpty()   ? QCoreApplication::translate("Window", "Not saved")
        : page->pending()          ? QCoreApplication::translate("Window", "Saving…")
        : page->backup().isEmpty() ? QCoreApplication::translate("Window", "Draft saved")
                                   : QCoreApplication::translate("Window", "Saved");
    status->setText(
        QCoreApplication::translate("Window", "  %1    ·    Ln %2, Col %3    ·    %4 characters")
            .arg(state)
            .arg(cursor.blockNumber() + 1)
            .arg(cursor.block().text().left(cursor.positionInBlock()).toUcs4().size() + 1)
            .arg(page->characters()));
    details->setText(QCoreApplication::translate("Window", "%1%    ·    %2  ")
                         .arg(page->zoom)
                         .arg(page->encoding()));
}
