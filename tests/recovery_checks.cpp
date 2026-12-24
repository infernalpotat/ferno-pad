#include "recovery_checks.h"
#include "window.h"
#include <QFileDialog>
#include <QLayout>
#include <QMenu>
#include <QPushButton>
#include <QtTest>

namespace {
struct Files {
    QTemporaryDir dir;
    Locations paths{dir.filePath("data"), dir.filePath("state"), dir.filePath("config")};
    Page *conflict(Window &window, QString name = "note.md") {
        const auto path = dir.filePath(name);
        const auto original = store(path, {}, "\xef\xbb\xbf# First\r\n");
        window.openFile(path);
        store(path, original, "external");
        window.current()->insertPlainText("Café ");
        return window.current();
    }
};
void click(const char *button) {
    auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
    QVERIFY(dialog);
    auto *cancel = dialog->findChild<QPushButton *>("cancelClose");
    auto *choice = dialog->findChild<QPushButton *>(button);
    if (!cancel || !choice || !cancel->isDefault()) {
        dialog->reject();
        QFAIL("Unexpected recovery prompt or default");
    }
    choice->click();
}
void discardChoice(Window &window, bool confirm, const char *next = nullptr) {
    QTimer::singleShot(0, &window, [&window, confirm, next] {
        QTimer::singleShot(0, &window, [&window, confirm, next] {
            if (next)
                RecoveryChecks::choose(window, next);
            click(confirm ? "confirm" : "cancelClose");
        });
        click("discardChanges");
    });
}
} // namespace

void RecoveryChecks::choose(Window &window, const char *button) {
    QTimer::singleShot(0, &window, [button] { click(button); });
}
void RecoveryChecks::restart() {
    Files files;
    QString draft, other;
    {
        Window window(files.paths);
        auto *page = files.conflict(window);
        QVERIFY(!page->flush());
        page->insertPlainText("more ");
        window.newTab();
        other = window.current()->path();
        window.current()->setPlainText("another tab");
        choose(window, "keepDraft");
        QVERIFY(window.close());
        draft = page->path();
        QVERIFY(page->backup().isEmpty());
        QVERIFY(!page->pending());
        QVERIFY(draft.startsWith(files.paths.data + "/"));
        QCOMPARE(readFile(draft).bytes, "\xef\xbb\xbf"
                                        "Café more # First\r\n");
        QCOMPARE(readFile(other).bytes, "another tab");
        QCOMPARE(readFile(files.dir.filePath("note.md")).bytes, "external");
    }
    Window reopened(files.paths);
    QCOMPARE(reopened.current()->path(), draft);
    QCOMPARE(reopened.current()->content(), "Café more # First\n");
    QVERIFY(reopened.close());
}
void RecoveryChecks::tabClose() {
    Files files;
    Window window(files.paths);
    auto *page = files.conflict(window);
    auto *tabs = window.findChild<QTabBar *>();
    choose(window, "retrySave");
    tabs->tabCloseRequested(1);
    QCOMPARE(tabs->count(), 2);
    QVERIFY(page->pending());
    choose(window, "keepDraft");
    tabs->tabCloseRequested(1);
    QCOMPARE(window.current(), page);
    QVERIFY(page->backup().isEmpty());
    page->setPlainText("Fresh title");
    QCOMPARE(tabs->tabText(1), "Fresh title");
    QVERIFY(page->flush());
    QCOMPARE(readFile(page->path()).bytes, "\xef\xbb\xbf"
                                           "Fresh title");
    QCOMPARE(readFile(files.dir.filePath("note.md")).bytes, "external");

    tabs->setCurrentIndex(0);
    const auto previous = window.current()->path();
    store(previous, readFile(previous), "saved draft");
    window.current()->setPlainText("unsaved draft");
    tabs->setCurrentIndex(1);
    discardChoice(window, true);
    tabs->tabCloseRequested(0);
    QCOMPARE(tabs->count(), 1);
    QCOMPARE(readFile(previous).bytes, "saved draft");
    QVERIFY(window.close());
}
void RecoveryChecks::discard() {
    Files files;
    Window window(files.paths);
    auto *first = files.conflict(window);
    auto *second = files.conflict(window, "other.md");
    discardChoice(window, false);
    QVERIFY(!window.close());
    QCOMPARE(window.current(), first);
    discardChoice(window, true, "cancelClose");
    QVERIFY(!window.close());
    QCOMPARE(window.current(), second);
    QVERIFY(first->pending());
    QVERIFY(second->pending());
    QCOMPARE(first->content(), "Café # First\n");
    QCOMPARE(second->content(), first->content());
    auto *tabs = window.findChild<QTabBar *>();
    discardChoice(window, true);
    tabs->tabCloseRequested(1);
    QCOMPARE(tabs->count(), 2);
    discardChoice(window, true);
    QVERIFY(window.close());
    QCOMPARE(readFile(files.dir.filePath("note.md")).bytes, "external");
    QCOMPARE(readFile(files.dir.filePath("other.md")).bytes, "external");
}
void RecoveryChecks::saveCopy() {
    Files files;
    Window window(files.paths);
    auto *page = files.conflict(window);
    const auto copy = files.dir.filePath("recovered.md");
    auto save = [&](bool accept) {
        QTimer::singleShot(0, &window, [&, accept] {
            QTimer::singleShot(0, &window, [&, accept] {
                auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                QVERIFY(dialog);
                if (accept) {
                    dialog->selectFile(copy);
                    static_cast<QDialog *>(dialog)->accept();
                } else
                    dialog->reject();
            });
            click("saveCopy");
        });
        return window.close();
    };
    QVERIFY(!save(false));
    QVERIFY(page->pending());
    QVERIFY(save(true));
    QCOMPARE(readFile(copy).bytes, "\xef\xbb\xbf"
                                   "Café # First\r\n");
    QCOMPARE(readFile(files.dir.filePath("note.md")).bytes, "external");
}

void RecoveryChecks::sessionFailure() {
    Files files;
    QString draft;
    const auto state = files.paths.state + "/session.json";
    {
        Window window(files.paths);
        auto *page = files.conflict(window);
        auto previous = readFile(state);
        auto changed = store(state, previous, previous.bytes + " ");
        QTimer::singleShot(0, &window, [&window] {
            choose(window, "cancelClose");
            click("keepDraft");
        });
        QVERIFY(!window.close());
        draft = page->path();
        QVERIFY(page->backup().isEmpty());
        QVERIFY(!page->pending());
        QCOMPARE(page->content(), "Café # First\n");
        choose(window, "quitWithoutTabs");
        QVERIFY(window.close());
        QCOMPARE(readFile(state), changed);
        QCOMPARE(readFile(files.dir.filePath("note.md")).bytes, "external");
    }
    Session reopened(files.paths);
    QVERIFY(reopened.orphans().contains(draft));
    QCOMPARE(readFile(draft).bytes, "\xef\xbb\xbf"
                                    "Café # First\r\n");
}

void RecoveryChecks::quitRoutes() {
    Files files;
    Window window(files.paths);
    auto *first = files.conflict(window);
    auto *other = files.conflict(window, "second.md");
    window.layout()->setSizeConstraint(QLayout::SetNoConstraint);
    window.show();
    QApplication::processEvents();
    auto *close = window.findChild<QToolButton *>("closeWindow");
    QVERIFY(close);
    QTimer::singleShot(0, &window, [&window] {
        QCloseEvent nested;
        QApplication::sendEvent(&window, &nested);
        QVERIFY(!nested.isAccepted());
        choose(window, "cancelClose");
        click("keepDraft");
    });
    close->click();
    QVERIFY(window.isVisible());
    QVERIFY(first->backup().isEmpty());
    QVERIFY(other->pending());
    QCOMPARE(readFile(first->path()).bytes, "\xef\xbb\xbf"
                                            "Café # First\r\n");
    auto *bar = window.findChild<QMenuBar *>("commands");
    QVERIFY(bar);
    QAction *quit = nullptr;
    for (auto *action : bar->actions().first()->menu()->actions())
        if (action->shortcut() == QKeySequence::Quit)
            quit = action;
    QVERIFY(quit);
    choose(window, "keepDraft");
    quit->trigger();
    QVERIFY(!window.isVisible());
    QVERIFY(other->backup().isEmpty());
    QCOMPARE(readFile(files.dir.filePath("second.md")).bytes, "external");
}

void RecoveryChecks::discardWithSessionFailure() {
    Files files;
    Window window(files.paths);
    auto *page = files.conflict(window);
    window.newTab();
    const auto state = files.paths.state + "/session.json";
    auto previous = readFile(state);
    auto changed = store(state, previous, previous.bytes + " ");
    choose(window, "cancelClose");
    QVERIFY(!window.close());
    QCOMPARE(window.current(), page);
    discardChoice(window, true, "cancelClose");
    QVERIFY(!window.close());
    QVERIFY(page->pending());
    QCOMPARE(page->content(), "Café # First\n");
    discardChoice(window, true, "quitWithoutTabs");
    QVERIFY(window.close());
    QCOMPARE(readFile(state), changed);
    QCOMPARE(readFile(files.dir.filePath("note.md")).bytes, "external");
}
