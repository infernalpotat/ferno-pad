#include "app_name.h"
#include "markdown_checks.h"
#include "recovery_checks.h"
#include "search.h"
#include "session.h"
#include "storage.h"
#include "theme_names.h"
#include "window.h"
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTabBar>
#include <QToolButton>
#include <QtTest>
#include <cstring>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>
namespace {
// The offscreen backend has no window manager to negotiate dialog size hints.
struct OffscreenDialogs : QObject {
    bool eventFilter(QObject *target, QEvent *event) override {
        // QMessageBox sets a fixed platform window size in showEvent even without a layout.
        // Let the offscreen test inspect and dismiss the modal without native sizing.
        if (event->type() == QEvent::Show && qobject_cast<QMessageBox *>(target))
            return true;
        if (event->type() == QEvent::Polish) {
            auto *dialog = qobject_cast<QDialog *>(target);
            if (dialog && dialog->layout())
                dialog->layout()->setSizeConstraint(QLayout::SetNoConstraint);
        }
        return false;
    }
    OffscreenDialogs() {
        if (QApplication::platformName() == "offscreen")
            qApp->installEventFilter(this);
    }
};
enum Fault {
    None,
    DataSync,
    DirectorySync,
    Read,
    Write,
    Verify,
    Mode,
    Group,
    Owner,
    Stat,
    Attributes,
    AttributeError,
    PortalName,
    SameSizeName,
    MountError,
    MissingMountId,
    UnknownMount
};
thread_local Fault fault = None;
std::atomic_bool failWorkerSync = false;
} // namespace
extern "C" {
int __real_fsync(int fd);
int __wrap_fsync(int fd) {
    struct stat s{};
    fstat(fd, &s);
    if ((failWorkerSync && S_ISDIR(s.st_mode)) ||
        fault == (S_ISDIR(s.st_mode) ? DirectorySync : DataSync)) {
        errno = ENOSPC;
        return -1;
    }
    return __real_fsync(fd);
}
int __real_fstat(int, struct stat *);
int __wrap_fstat(int fd, struct stat *s) {
    int result = __real_fstat(fd, s);
    if (fault == Owner)
        s->st_uid++;
    return fault == Stat ? -1 : result;
}
int __real_statx(int, const char *, int, unsigned, struct statx *);
int __wrap_statx(int fd, const char *path, int flags, unsigned mask, struct statx *info) {
    if (fault == MountError) {
        errno = EPERM;
        return -1;
    }
    int result = __real_statx(fd, path, flags, mask, info);
    if (fault == MissingMountId)
        info->stx_mask &= ~STATX_MNT_ID;
    if (fault == UnknownMount)
        info->stx_mnt_id = 0;
    return result;
}
ssize_t __real_flistxattr(int, char *, size_t);
ssize_t __wrap_flistxattr(int fd, char *list, size_t size) {
    if (fault == AttributeError) {
        errno = EACCES;
        return -1;
    }
    if (fault == PortalName || fault == SameSizeName || fault == MountError ||
        fault == MissingMountId || fault == UnknownMount) {
        char name[] = "user.document-portal.host-path";
        if (fault == SameSizeName)
            name[sizeof(name) - 2] = 'x';
        if (size >= sizeof(name))
            std::memcpy(list, name, sizeof(name));
        return sizeof(name);
    }
    return fault == Attributes ? 1 : __real_flistxattr(fd, list, size);
}
int __real_fchown(int, uid_t, gid_t);
int __wrap_fchown(int fd, uid_t uid, gid_t gid) {
    return fault == Group ? -1 : __real_fchown(fd, uid, gid);
}
int __real_fchmod(int, mode_t);
int __wrap_fchmod(int fd, mode_t mode) {
    return fault == Mode ? -1 : __real_fchmod(fd, mode);
}
ssize_t __real_read(int, void *, size_t);
ssize_t __wrap_read(int fd, void *buf, size_t size) {
    if (fault == Read) {
        errno = EIO;
        return -1;
    }
    return __real_read(fd, buf, size);
}
ssize_t __real_write(int, const void *, size_t);
ssize_t __wrap_write(int fd, const void *buf, size_t size) {
    if (fault == Write) {
        errno = ENOSPC;
        return -1;
    }
    if (fault == Verify)
        return __real_write(fd, QByteArray(size, 'x').constData(), size);
    return __real_write(fd, buf, size);
}
}
class Checks : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QApplication::setWindowIcon(QIcon(editorIcon));
    }

    void appIcon() {
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        const auto image = w.windowIcon().pixmap(QSize(512, 512), 1.0).toImage();
        QCOMPARE(image.size(), QSize(512, 512));
        QVERIFY(image.hasAlphaChannel());
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        auto *mark = w.findChild<QLabel *>("appIcon");
        QVERIFY(mark);
        const auto pixmap = mark->pixmap();
        QVERIFY(!pixmap.isNull());
        QCOMPARE(pixmap.toImage(),
                 w.windowIcon().pixmap(QSize(22, 22), w.devicePixelRatioF()).toImage());
    }

    void markdownSwitch() {
        MarkdownChecks::switchViews();
    }
    void markdownTabs() {
        MarkdownChecks::tabsAndFiles();
    }
    void markdownRestore() {
        MarkdownChecks::restoreSource();
    }
    void markdownResources() {
        MarkdownChecks::inertContent();
    }
    void markdownLimits() {
        OffscreenDialogs sizing;
        MarkdownChecks::limits();
    }
    void draftTabTitles() {
        QTemporaryDir dir;
        Locations paths{dir.filePath("data"), dir.filePath("state"), dir.filePath("config")};
        {
            Window w(paths);
            auto *tabs = w.findChild<QTabBar *>();
            auto *draft = w.current();
            const auto fallback = tabs->tabText(0);
            QVERIFY(!fallback.isEmpty());
            draft->insertPlainText("Café & tea\nShopping list");
            QCOMPARE(tabs->tabText(0), "Café && tea"); // Qt escapes literal ampersands.
            QCOMPARE(w.windowTitle(), fallback + " — FernoPad");
            draft->insertPlainText(" for Friday");
            QCOMPARE(tabs->tabText(0), "Café && tea");
            draft->moveCursor(QTextCursor::Start);
            draft->insertPlainText("Menu\n");
            QCOMPARE(tabs->tabText(0), "Menu");
            draft->undo();
            QCOMPARE(tabs->tabText(0), "Café && tea");
            const QString longLine = QString("Notes ").repeated(500);
            draft->setPlainText(longLine);
            QVERIFY(tabs->tabText(0).startsWith("Notes"));
            QVERIFY(tabs->tabText(0).size() < longLine.size());
            QCOMPARE(draft->content(), longLine);
            draft->setPlainText("  \t\nSecond line");
            QCOMPARE(tabs->tabText(0), fallback);
            w.newTab();
            w.current()->setPlainText("Other draft");
            tabs->moveTab(0, 1);
            draft->setPlainText("  Weekend plans  \nMeet at noon");
            QCOMPARE(tabs->tabText(0), "Other draft");
            QCOMPARE(tabs->tabText(1), "Weekend plans");
            tabs->setCurrentIndex(1);
            QVERIFY(w.close());
        }
        Window restored(paths);
        auto *tabs = restored.findChild<QTabBar *>();
        QCOMPARE(tabs->tabText(1), "Weekend plans");
        QVERIFY(restored.saveTo(dir.filePath("plans.txt"), {}));
        QCOMPARE(restored.windowTitle(), "plans.txt — FernoPad");
        QCOMPARE(tabs->tabText(1), "plans.txt");
        restored.current()->setPlainText("New heading");
        QCOMPARE(tabs->tabText(1), "plans.txt");
        QVERIFY(restored.close());
    }
    void streamlinedLayout() {
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        w.layout()->setSizeConstraint(QLayout::SetNoConstraint);
        w.resize(960, 500);
        w.show();
        QApplication::processEvents();
        auto *tabs = w.findChild<QTabBar *>();
        auto *plus = w.findChild<QToolButton *>("newTab");
        auto *menu = w.findChild<QMenuBar *>("commands");
        QVERIFY(tabs && menu && plus);
        QVERIFY(menu->isVisible());
        QVERIFY(!menu->actions().isEmpty());
        QCOMPARE(tabs->parentWidget()->mapTo(&w, QPoint()).y(), 0);
        QVERIFY(tabs->mapTo(&w, tabs->rect().bottomLeft()).y() < menu->mapTo(&w, QPoint()).y());
        QVERIFY(menu->mapTo(&w, menu->rect().bottomLeft()).y() <
                w.current()->mapTo(&w, QPoint()).y());
        QVERIFY(!menu->cornerWidget(Qt::TopRightCorner));
        // Styles such as Breeze request the main window's empty default menu bar.
        w.menuBar();
        QApplication::processEvents();
        QCOMPARE(tabs->parentWidget()->mapTo(&w, QPoint()).y(), 0);
        auto gap = [&] {
            return plus->mapTo(&w, QPoint()).x() -
                   tabs->mapTo(&w, tabs->tabRect(tabs->count() - 1).topRight()).x();
        };
        QVERIFY(gap() > 0 && gap() < 25);
        auto *first = w.current();
        first->setPlainText("one");
        QVERIFY(first->flush());
        QCOMPARE(w.findChild<QLabel *>("saveState")->text(), "Draft saved");
        QCOMPARE(w.findChild<QLabel *>("characters")->text(), "3 characters");
        QCOMPARE(w.findChild<QLabel *>("position")->text(), "Ln 1, Col 1");
        QTest::mouseClick(plus, Qt::LeftButton);
        QApplication::processEvents();
        QCOMPARE(tabs->count(), 2);
        QVERIFY(gap() > 0 && gap() < 25);
        auto *second = w.current();
        QVERIFY(first != second);
        tabs->moveTab(1, 0);
        QCOMPARE(w.current(), second);
        QVERIFY(second->isVisible());
        QTest::mouseClick(tabs, Qt::LeftButton, Qt::NoModifier, tabs->tabRect(1).center());
        QCOMPARE(w.current(), first);
        QVERIFY(first->isVisible());
        QTest::mouseClick(tabs->tabButton(0, QTabBar::RightSide), Qt::LeftButton);
        QCOMPARE(w.current(), first);
        QCOMPARE(tabs->count(), 1);
        w.resize(535, 400);
        for (int i = 0; i < 9; i++)
            w.newTab();
        QApplication::processEvents();
        QVERIFY(tabs->mapTo(&w, tabs->rect().topRight()).x() < plus->mapTo(&w, QPoint()).x());
        QVERIFY(plus->mapTo(&w, plus->rect().topRight()).x() <
                w.findChild<QToolButton *>("minimize")->mapTo(&w, QPoint()).x());
        if (qEnvironmentVariableIsSet("NOTEPAD_TEST_PREVIEWS"))
            QVERIFY(w.grab().save("build/Narrow.png"));
        QVERIFY(w.close());
    }
    void titleControls() {
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        w.layout()->setSizeConstraint(QLayout::SetNoConstraint);
        w.show();
        QApplication::processEvents();
        QVERIFY(w.windowFlags().testFlag(Qt::FramelessWindowHint));
        auto *maximize = w.findChild<QToolButton *>("maximize");
        auto *minimize = w.findChild<QToolButton *>("minimize");
        auto *close = w.findChild<QToolButton *>("closeWindow");
        auto *title = w.findChild<QWidget *>("titleStrip");
        QVERIFY(maximize && minimize && close && title);
        for (auto *button : {maximize, minimize, close}) {
            QVERIFY(!button->accessibleName().isEmpty());
            QVERIFY(button->isVisible());
        }
        QCOMPARE(w.childAt(1, 1)->cursor().shape(), Qt::SizeFDiagCursor);
        QCOMPARE(w.childAt(w.width() - 2, 1)->cursor().shape(), Qt::SizeBDiagCursor);
        QCOMPARE(w.childAt(1, w.height() / 2)->cursor().shape(), Qt::SizeHorCursor);
        QCOMPARE(w.childAt(w.width() / 2, 1)->cursor().shape(), Qt::SizeVerCursor);
        QTest::mouseClick(maximize, Qt::LeftButton);
        QTRY_VERIFY(w.isMaximized());
        QTRY_COMPARE(maximize->accessibleName(), "Restore");
        QVERIFY(w.childAt(1, 1)->cursor().shape() != Qt::SizeFDiagCursor);
        QTest::mouseDClick(title, Qt::LeftButton);
        QTRY_VERIFY(!w.isMaximized());
        QTest::mouseClick(minimize, Qt::LeftButton);
        QTRY_VERIFY(w.isMinimized());
        w.showNormal();
        auto *page = w.current();
        page->insertPlainText("close via title bar");
        QTest::mouseClick(close, Qt::LeftButton);
        QTRY_VERIFY(!w.isVisible());
        QCOMPARE(readFile(page->path()).bytes, "close via title bar");
    }
    void saveAsSuggestion() {
        OffscreenDialogs sizing;
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        auto *page = w.current();
        const auto draft = page->path();
        auto *bar = w.findChild<QMenuBar *>("commands");
        QVERIFY(bar && !bar->actions().isEmpty());
        auto *file = bar->actions().first()->menu();
        QVERIFY(file);
        QAction *saveAs = nullptr;
        for (auto *action : file->actions())
            if (action->shortcut() == QKeySequence("Ctrl+Shift+S"))
                saveAs = action;
        QVERIFY(saveAs);
        auto suggestion = [&] {
            QString selected;
            QTimer::singleShot(0, &w, [&] {
                auto *picker = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                QVERIFY(picker);
                selected = picker->selectedFiles().value(0);
                picker->reject();
            });
            saveAs->trigger();
            return QFileInfo(selected);
        };
        page->setPlainText("  Café & tea  \nTomorrow");
        const auto first = suggestion();
        QCOMPARE(first.fileName(), "Café & tea.txt");
        page->setPlainText("../plans/April.txt");
        const auto safe = suggestion();
        QCOMPARE(safe.absolutePath(), first.absolutePath());
        QCOMPARE(safe.fileName(), "plans April.txt");
        page->setPlainText("  \nBody");
        QCOMPARE(suggestion().fileName(), "Untitled 1.txt");
        const QString heading = "A" + QString("🌱").repeated(200);
        page->setPlainText(heading);
        const auto name = suggestion().fileName();
        QVERIFY(name.startsWith("A🌱") && name.endsWith(".txt"));
        QVERIFY(name.toUtf8().size() <= 255);
        QVERIFY(!name.contains(QChar::ReplacementCharacter));
        QCOMPARE(page->path(), draft);
        QCOMPARE(page->content(), heading);
        const auto named = dir.filePath("saved.md");
        QTimer::singleShot(0, &w, [&] {
            auto *picker = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            QVERIFY(picker);
            picker->selectFile(named);
            if (picker->selectedFiles().value(0) != named) {
                picker->reject();
                QFAIL("Could not override the suggested name");
            }
            static_cast<QDialog *>(picker)->accept();
        });
        saveAs->trigger();
        QCOMPARE(page->path(), named);
        QCOMPARE(readFile(named).bytes, heading.toUtf8());
        QCOMPARE(suggestion().absoluteFilePath(), named);
        QVERIFY(w.close());
    }
    void cancelAndDiscard() {
        OffscreenDialogs sizing;
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        auto *page = w.current();
        auto path = page->path();
        page->setPlainText("keep");
        QVERIFY(page->flush());
        auto *tabs = w.findChild<QTabBar *>();
        auto choose = [&](QDialogButtonBox::StandardButton choice) {
            QTimer::singleShot(0, this, [choice] {
                auto *box = QApplication::activeModalWidget()->findChild<QDialogButtonBox *>();
                QVERIFY(box);
                if (choice == QDialogButtonBox::Save)
                    QTimer::singleShot(0, box->parent(), [] {
                        auto *picker =
                            qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                        QVERIFY(picker);
                        picker->reject();
                    });
                box->button(choice)->click();
            });
            tabs->tabCloseRequested(0);
        };
        choose(QDialogButtonBox::Cancel);
        QCOMPARE(w.current(), page);
        choose(QDialogButtonBox::Save);
        QCOMPARE(w.current(), page);
        QCOMPARE(readFile(path).bytes, "keep");
        choose(QDialogButtonBox::Discard);
        QVERIFY(w.current() != page);
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(w.close());
    }
    void partialSaveAll() {
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        auto *first = w.current();
        auto path = first->path();
        store(path, readFile(path), "external");
        first->setPlainText("local");
        w.newTab();
        auto good = w.current()->path();
        w.current()->setPlainText("other edit");
        for (auto *item : w.findChildren<QAction *>())
            if (item->text() == "Save all")
                item->trigger();
        QCOMPARE(w.current(), first);
        QVERIFY(!first->error().isEmpty());
        QCOMPARE(readFile(good).bytes, "other edit");
        QCOMPARE(readFile(path).bytes, "external");
        QVERIFY(w.saveTo(dir.filePath("copy.txt"), {}));
        QVERIFY(w.close());
    }
    void backupSyncRetry() {
        QTemporaryDir root;
        const auto path = root.filePath("named");
        const auto backup = root.filePath("before");
        const auto original = store(path, {}, "start");
        Writer writer;
        Page page(writer, path, backup);
        failWorkerSync = true;
        page.setPlainText("updated");
        auto ok = page.flush();
        failWorkerSync = false;
        QVERIFY(!ok);
        QCOMPARE(readFile(path), original);
        QVERIFY(page.flush(true));
        QCOMPARE(readFile(path).bytes, "updated");
        QCOMPARE(readFile(backup).bytes, "start");
    }
    void crashRecovery() {
        const auto childRoot = qEnvironmentVariable("NOTEPAD_CRASH_FIXTURE");
        if (!childRoot.isEmpty()) {
            Window w({childRoot + "/data", childRoot + "/state", childRoot + "/config"});
            w.current()->insertPlainText("first");
            w.newTab();
            w.current()->insertPlainText("second");
            for (auto *page : w.findChildren<Page *>())
                QVERIFY(page->flush());
            std::_Exit(0);
        }
        QTemporaryDir dir;
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("NOTEPAD_CRASH_FIXTURE", dir.path());
        process.setProcessEnvironment(env);
        process.start(QCoreApplication::applicationFilePath(), {"crashRecovery"});
        QVERIFY(process.waitForFinished());
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 0);
        Window restored({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        QCOMPARE(restored.current()->content(), "second");
        restored.findChild<QTabBar *>()->setCurrentIndex(0);
        QCOMPARE(restored.current()->content(), "first");
        QVERIFY(restored.close());
    }
    void keyboard() {
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        w.layout()->setSizeConstraint(QLayout::SetNoConstraint);
        w.show();
        QApplication::processEvents();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        auto *page = w.current();
        QTest::keyClicks(page, "testing");
        QTest::keyClick(page, Qt::Key_F, Qt::ControlModifier);
        auto *input = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        QVERIFY(input);
        QTest::keyClicks(input, "test");
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(page->textCursor().selectedText(), "test");
        QTest::keyClick(input, Qt::Key_Escape);
        QVERIFY(page->hasFocus());
        QTest::keyClick(page, Qt::Key_T, Qt::ControlModifier);
        QVERIFY(w.current() != page);
        QTest::keyClick(w.current(), Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(w.current(), page);
        QTest::keyClick(page, Qt::Key_Tab, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(w.current() != page);
        QTest::keyClick(w.current(), Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(w.current(), page);
        QTest::keyClick(page, Qt::Key_H, Qt::ControlModifier);
        QVERIFY(w.findChildren<QLineEdit *>().size() >= 2);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QVERIFY(w.close());
    }
    void recoveryAndSameName() {
        QTemporaryDir dir;
        Window w({dir.filePath("data"), dir.filePath("state"), dir.filePath("config")});
        QVERIFY(QDir(dir.path()).mkdir("other"));
        const QString a = dir.filePath("a.txt"), b = dir.filePath("other/a.txt");
        store(a, {}, "before");
        store(b, {}, "another");
        w.openFile(a);
        auto *page = w.current();
        w.openFile(b);
        auto *tabs = w.findChild<QTabBar *>();
        QVERIFY(tabs->tabText(1) != tabs->tabText(2));
        w.openFile(a);
        QCOMPARE(w.current(), page);
        page->setPlainText("now");
        QVERIFY(page->flush());
        for (auto *item : w.findChildren<QAction *>())
            if (item->text() == "Open pre-edit copy")
                item->trigger();
        QVERIFY(w.current() != page);
        QCOMPARE(w.current()->content(), "before");
        QVERIFY(w.current()->backup().isEmpty());
        QCOMPARE(readFile(a).bytes, "now");
        QVERIFY(w.close());
    }
    void restoreTheme() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        QString previous = "Light";
        for (const auto &name : themeNames) {
            Window w(paths);
            auto *selected = w.findChild<QAction *>("theme-" + previous);
            QVERIFY(selected && selected->isChecked());
            auto *next = w.findChild<QAction *>("theme-" + name);
            QVERIFY2(next, qPrintable(name));
            next->trigger();
            QCOMPARE(selected->isChecked(), selected == next);
            previous = name;
            QVERIFY(w.close());
        }
        Window restored(paths);
        auto *last = restored.findChild<QAction *>("theme-" + previous);
        QVERIFY(last && last->isChecked());
        QVERIFY(restored.close());
    }
    void appearance() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        QString draft;
        {
            Window w(paths);
            draft = w.current()->path();
            w.current()->setPlainText("Field notes\n\nWalk north along the coast.\nBring a "
                                      "notebook and a pencil.\n\nMeet by the lighthouse at 9.\n");
            w.newTab();
            w.current()->setPlainText("Second");
            w.findChild<QTabBar *>()->setCurrentIndex(0);
            const auto content = w.current()->content();
            auto submenu = [](const QWidget *parent, const QString &title) -> QMenu * {
                for (auto *action : parent->actions())
                    if (action->text().remove('&') == title)
                        return action->menu();
                return nullptr;
            };
            auto *bar = w.findChild<QMenuBar *>("commands");
            QVERIFY(bar);
            auto *view = submenu(bar, "View");
            QVERIFY(view);
            auto *themes = submenu(view, "Theme");
            QVERIFY(themes);
            QSet<QRgb> canvases;
            for (const auto &name : themeNames) {
                auto *action = themes->findChild<QAction *>("theme-" + name);
                QVERIFY2(action, qPrintable(name));
                QVERIFY(themes->actions().contains(action));
                QCOMPARE(action->text(), name);
                QVERIFY(!action->icon().isNull());
                action->trigger();
                QCOMPARE(w.current()->content(), content);
                QVERIFY(action->isChecked());
                w.resize(820, 480);
                w.layout()->setSizeConstraint(QLayout::SetNoConstraint);
                w.show();
                QApplication::processEvents();
                const auto canvas = w.current()->palette().color(QPalette::Base);
                QVERIFY2(!canvases.contains(canvas.rgb()), qPrintable(name));
                canvases.insert(canvas.rgb());
                if (name == "OLED Black")
                    QCOMPARE(canvas, QColor(Qt::black));
                const auto barImage = w.statusBar()->grab().toImage();
                const int x = barImage.width() / 2;
                QCOMPARE(barImage.pixelColor(x, 0), barImage.pixelColor(x, 4));
                if (qEnvironmentVariableIsSet("NOTEPAD_TEST_PREVIEWS")) {
                    QVERIFY(w.current()->flush());
                    QApplication::processEvents();
                    QVERIFY(w.grab().save("build/" + name + ".png"));
                }
            }
            QPrinter printer;
            printer.setOutputFormat(QPrinter::PdfFormat);
            printer.setOutputFileName(root.filePath("printed.pdf"));
            w.current()->print(&printer);
            QVERIFY(readFile(printer.outputFileName()).bytes.startsWith("%PDF"));
            QVERIFY(w.close());
        }
        {
            Session s(paths);
            QCOMPARE(s.theme, "Charcoal");
            QFont font("Monospace", 19);
            s.savePreferences(s.theme, {{draft, font.toString()}}, true);
        }
        {
            Window w(paths);
            QCOMPARE(w.current()->baseFont.pointSize(), 19);
            w.findChild<QTabBar *>()->setCurrentIndex(1);
            QCOMPARE(w.current()->baseFont.pointSize(), 12);
            QVERIFY(w.close());
        }
    }
    void changedDraft() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        Window w(paths);
        auto draft = w.current()->path();
        store(draft, readFile(draft), "other");
        w.current()->insertPlainText("local");
        QVERIFY(!w.current()->flush());
        QVERIFY(w.saveTo(root.filePath("copy"), {}));
        QVERIFY(QFileInfo::exists(draft));
        QCOMPARE(readFile(draft).bytes, "other");
        w.newTab();
        auto blank = w.current()->path();
        store(blank, readFile(blank), "unrelated");
        auto *tabs = w.findChild<QTabBar *>();
        tabs->tabCloseRequested(tabs->currentIndex());
        QVERIFY(QFileInfo::exists(blank));
        QCOMPARE(readFile(blank).bytes, "unrelated");
    }
    void restoreSelectionAfterSyncFailure() {
        OffscreenDialogs sizing;
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        QString selected;
        {
            Window w(paths);
            w.newTab();
            auto *tabs = w.findChild<QTabBar *>();
            selected = w.current()->path();
            bool warned = false;
            {
                QScopedValueRollback<Fault> injection(fault, DirectorySync);
                QTimer::singleShot(0, &w, [&] {
                    auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    QVERIFY(dialog);
                    warned = dialog->text().contains("Session not saved");
                    dialog->accept();
                });
                tabs->setCurrentIndex(0);
            }
            QVERIFY(warned);
            tabs->setCurrentIndex(1);
            QCOMPARE(w.current()->path(), selected);
            QVERIFY(w.close());
        }
        Session restored(paths);
        QCOMPARE(restored.active, selected);
    }
    void postCommitRetry() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        Session s(paths);
        auto path = s.draft();
        {
            QScopedValueRollback<Fault> injection(fault, DirectorySync);
            QVERIFY_THROWS_EXCEPTION(Problem, s.saveTabs({path}, path, {}));
            QVERIFY(s.tabs.isEmpty());
            QVERIFY_THROWS_EXCEPTION(Problem, s.savePreferences("Paper", {}, false));
        }
        QVERIFY_THROWS_NO_EXCEPTION(s.saveTabs({path}, path, {}));
        QVERIFY_THROWS_NO_EXCEPTION(s.savePreferences("Paper", {}, false));
        Writer writer;
        Page page(writer, path, {});
        failWorkerSync = true;
        page.insertPlainText("new");
        QVERIFY(!page.flush());
        failWorkerSync = false;
        QCOMPARE(readFile(path).bytes, "new");
        const auto synced = readFile(path);
        QVERIFY(page.flush(true));
        QCOMPARE(readFile(path), synced);
    }
    void incompatibleReplacement() {
        QTemporaryDir root;
        Writer writer;
        auto dest = root.filePath("binary");
        auto binary = store(dest, {}, QByteArray(5, 0));
        auto draft = root.filePath("draft");
        store(draft, {}, "replace");
        Page page(writer, draft, {});
        QVERIFY_THROWS_EXCEPTION(Problem, page.saveAs(dest, binary, root.filePath("backup")));
        QCOMPARE(readFile(dest), binary);
        const auto mixed = store(dest, binary, "a\r\nb\rc");
        QVERIFY_THROWS_EXCEPTION(Problem, page.saveAs(dest, mixed, root.filePath("backup")));
        QCOMPARE(readFile(dest), mixed);
        QVERIFY(!QFileInfo::exists(root.filePath("backup")));
        QCOMPARE(page.path(), draft);
    }
    void saveAsLifecycle() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        auto dest = root.filePath("document.txt");
        Window w(paths);
        auto *page = w.current();
        auto draft = page->path();
        page->insertPlainText("text");
        QVERIFY(w.saveTo(dest, {}));
        QVERIFY(!QFileInfo::exists(draft));
        QCOMPARE(readFile(dest).bytes, "text");
        w.openFile(dest);
        QCOMPARE(w.current(), page);
        page->insertPlainText("!");
        QVERIFY(page->flush());
        QCOMPARE(readFile(dest).bytes, "text!");
        QCOMPARE(readFile(page->backup()).bytes, "text");
        auto next = root.filePath("other");
        auto earlier = store(next, {}, "old");
        QVERIFY(w.saveTo(next, earlier));
        QCOMPARE(readFile(page->backup()).bytes, "old");
        QVERIFY_THROWS_EXCEPTION(Problem, page->saveAs(root.filePath("missing/dir"), {}, {}));
        QCOMPARE(page->path(), next);
        QCOMPARE(readFile(dest).bytes, "text!");
        auto tabs = w.findChild<QTabBar *>();
        tabs->tabCloseRequested(0);
        QVERIFY(w.current() != page);
        QCOMPARE(tabs->count(), 1);
        QVERIFY(w.close());
    }
    void pausedWrites() {
        QTemporaryDir root;
        auto file = root.filePath("paused");
        store(file, {}, "a");
        Writer writer;
        auto backup = root.filePath("before");
        store(backup, {}, "older");
        Page page(writer, file, backup);
        page.setPlainText("b");
        QVERIFY(page.flush());
        QCOMPARE(readFile(backup).bytes, "a");
        page.setPlainText(QString(QChar::Null));
        QTRY_VERIFY(!page.error().isEmpty());
        page.setPlainText("fixed");
        QVERIFY(!page.flush());
        QVERIFY(page.flush(true));
        QCOMPARE(readFile(file).bytes, "fixed");
        QCOMPARE(readFile(backup).bytes, "a");
    }
    void tabsAndActions() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        Window w(paths);
        auto *tabs = w.findChild<QTabBar *>();
        auto *first = w.current();
        auto fire = [&](QString shortcut) {
            for (auto *item : w.findChildren<QAction *>())
                if (item->shortcuts().contains(QKeySequence(shortcut))) {
                    item->trigger();
                    return;
                }
            QFAIL("Missing action");
        };
        first->setPlainText("First");
        fire("Ctrl+T");
        auto *second = w.current();
        second->setPlainText("Another");
        fire("Ctrl+A");
        fire("Ctrl+C");
        second->moveCursor(QTextCursor::End);
        fire("Ctrl+V");
        QCOMPARE(second->content(), "AnotherAnother");
        fire("Ctrl+Z");
        QCOMPARE(second->content(), "Another");
        fire("Ctrl+Y");
        QCOMPARE(second->content(), "AnotherAnother");
        fire("Ctrl+H");
        fire("Alt+Z");
        QCOMPARE(second->lineWrapMode(), QPlainTextEdit::NoWrap);
        fire("Ctrl+=");
        QCOMPARE(second->zoom, 110);
        QCOMPARE(first->zoom, 100);
        fire("Ctrl+0");
        QCOMPARE(second->zoom, 100);
        tabs->moveTab(1, 0);
        QCOMPARE(first->content(), "First");
        fire("Ctrl+Alt+S");
        QCOMPARE(readFile(first->path()).bytes, "First");
        QCOMPARE(readFile(second->path()).bytes, "AnotherAnother");
        QVERIFY(w.close());
    }
    void recoveryRestart() {
        OffscreenDialogs sizing;
        RecoveryChecks::restart();
    }
    void recoverySession() {
        OffscreenDialogs sizing;
        RecoveryChecks::sessionFailure();
    }
    void recoveryRoutes() {
        OffscreenDialogs sizing;
        RecoveryChecks::quitRoutes();
    }
    void recoveryDiscardSession() {
        OffscreenDialogs sizing;
        RecoveryChecks::discardWithSessionFailure();
    }
    void recoveryTab() {
        OffscreenDialogs sizing;
        RecoveryChecks::tabClose();
    }
    void recoveryDiscard() {
        OffscreenDialogs sizing;
        RecoveryChecks::discard();
    }
    void recoverySaveAs() {
        OffscreenDialogs sizing;
        RecoveryChecks::saveCopy();
    }
    void recoveryRetry() {
        OffscreenDialogs sizing;
        QTemporaryDir root;
        Window w({root.filePath("data"), root.filePath("state"), root.filePath("config")});
        auto *page = w.current();
        failWorkerSync = true;
        page->setPlainText("retry");
        const bool saved = page->flush();
        failWorkerSync = false;
        QVERIFY(!saved);
        RecoveryChecks::choose(w, "retrySave");
        QVERIFY(w.close());
        QVERIFY(!page->pending());
        QCOMPARE(readFile(page->path()).bytes, "retry");
    }
    void recoveryFullDisk() {
        OffscreenDialogs sizing;
        QTemporaryDir root;
        Window w({root.filePath("data"), root.filePath("state"), root.filePath("config")});
        auto *page = w.current();
        const auto path = page->path();
        store(path, readFile(path), "external");
        page->setPlainText("local");
        QVERIFY(!page->flush());
        QScopedValueRollback<Fault> injection(fault, Write);
        bool warned = false;
        QTimer::singleShot(0, &w, [&] {
            QTimer::singleShot(0, &w, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                QVERIFY(box);
                warned = box->text().contains("Could not keep a draft");
                box->accept();
            });
            auto *button = QApplication::activeModalWidget()->findChild<QPushButton *>("keepDraft");
            QVERIFY(button);
            button->click();
        });
        QVERIFY(!w.close());
        QVERIFY(warned);
        QCOMPARE(page->path(), path);
        QCOMPARE(page->content(), "local");
        QVERIFY(page->pending());
        QCOMPARE(readFile(path).bytes, "external");
    }
    void conflictOnQuit() {
        OffscreenDialogs sizing;
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        Window w(paths);
        auto file = root.filePath("active");
        auto initial = store(file, {}, "start");
        w.openFile(file);
        store(file, initial, "external");
        w.current()->insertPlainText("local ");
        bool prompted = false;
        QTimer::singleShot(0, &w, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            prompted = dialog->objectName() == "saveFailure";
            QTest::keyClick(dialog, Qt::Key_Escape);
        });
        QVERIFY(!w.close());
        QVERIFY(prompted);
        QVERIFY(!w.current()->error().isEmpty());
        QCOMPARE(readFile(file).bytes, "external");
        auto rescue = root.filePath("rescue");
        QVERIFY(w.saveTo(rescue, {}));
        QCOMPARE(readFile(rescue).bytes, "local start");
        QVERIFY(w.close());
    }
    void writing() {
        QTemporaryDir root;
        const auto path = root.filePath("text");
        const auto backup = root.filePath("backup");
        store(path, {}, "one\r\ntwo");
        Writer writer;
        Page page(writer, path, backup);
        page.moveCursor(QTextCursor::End);
        for (int i = 0; i < 150; i++)
            page.insertPlainText("λ");
        QTRY_VERIFY(!page.pending());
        QCOMPARE(page.error(), QString());
        QCOMPARE(readFile(backup).bytes, "one\r\ntwo");
        QCOMPARE(readFile(path).bytes,
                 QByteArray("one\r\ntwo") + QString(150, QChar(955)).toUtf8());
        store(path, readFile(path), "other");
        page.insertPlainText("!");
        QVERIFY(!page.flush());
        QCOMPARE(readFile(path).bytes, "other");
        QVERIFY(!page.error().isEmpty());
        const auto copy = root.filePath("copy");
        page.saveAs(copy, {}, root.filePath("copy-backup"));
        page.insertPlainText("ok");
        QVERIFY(page.flush());
        QVERIFY(readFile(copy).bytes.endsWith("!ok"));
        QCOMPARE(readFile(path).bytes, "other");
    }
    void searching() {
        QPlainTextEdit editor;
        editor.setPlainText("cat CAT catfish cat");
        SearchBar bar;
        bar.attach(&editor);
        bar.query->setText("cat");
        bar.replacement->setText("cats");
        bar.whole->setChecked(true);
        bar.matchCase->setChecked(true);
        bar.replaceAll();
        QCOMPARE(editor.toPlainText(), "cats CAT catfish cats");
        editor.undo();
        QCOMPARE(editor.toPlainText(), "cat CAT catfish cat");
        editor.moveCursor(QTextCursor::Start);
        QVERIFY(bar.find(true));
        QCOMPARE(editor.textCursor().selectionStart(), 16);
        bar.replaceOne();
        QCOMPARE(editor.toPlainText(), "cat CAT catfish cats");
    }
    void startup() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        QString draft;
        {
            Window w(paths);
            auto *editor = w.current();
            QVERIFY(editor);
            draft = editor->path();
            editor->insertPlainText("Hello world🙂");
            w.newTab();
            QVERIFY(w.current() != editor);
            w.current()->insertPlainText("Second");
            QVERIFY(w.close());
        }
        {
            Window w(paths);
            QCOMPARE(w.current()->toPlainText(), "Second");
            QCOMPARE(readFile(draft).bytes, QString("Hello world🙂").toUtf8());
            QCOMPARE(w.findChildren<Page *>().size(), 2);
        }
    }
    void injectedFailures() {
        QTemporaryDir root;
        const QString path = root.filePath("data");
        auto original = store(path, {}, "initial");
        QVERIFY(!chmod(QFile::encodeName(root.path()), 0500));
        QVERIFY_THROWS_EXCEPTION(Problem, store(path, original, "failed"));
        QVERIFY(!chmod(QFile::encodeName(root.path()), 0700));
        for (auto failure :
             {DataSync, Read, Write, Verify, Mode, Group, Owner, Stat, Attributes, AttributeError,
              PortalName, SameSizeName, MountError, MissingMountId, UnknownMount, DirectorySync}) {
            {
                QScopedValueRollback<Fault> injection(fault, failure);
                QVERIFY_THROWS_EXCEPTION(Problem, store(path, original, "changed"));
            }
            QCOMPARE(readFile(path).bytes, failure == DirectorySync ? "changed" : "initial");
            QCOMPARE(QDir(root.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);
        }
    }
    void protection() {
        QTemporaryDir root;
        const auto path = root.filePath("text");
        auto version = store(path, {}, "original");
        QVERIFY_THROWS_EXCEPTION(Problem, store(root.filePath("missing/file"), {}, "x"));
        QVERIFY(::link(QFile::encodeName(path), QFile::encodeName(root.filePath("alias"))) == 0);
        QVERIFY_THROWS_EXCEPTION(Problem, readFile(path));
        QVERIFY(QFile::remove(root.filePath("alias")));
        for (auto mode : {0400, 04700}) {
            QVERIFY(!chmod(QFile::encodeName(path), mode));
            QVERIFY_THROWS_EXCEPTION(Problem, store(path, version, "x"));
        }
        QVERIFY(!chmod(QFile::encodeName(path), 0640));
        QCOMPARE(store(path, readFile(path), "next").mode & 0777, 0640u);
    }
    void moreFormats() {
        QVERIFY(Format{}.description().contains("LF"));
        QVERIFY(decode("a\r\n").format.description().contains("CRLF"));
        QVERIFY(decode("a\r").format.description().contains("CR"));
        QVERIFY(decode(QByteArray::fromHex("fffe")).format.description().contains("BOM"));
        QVERIFY_THROWS_EXCEPTION(Problem, encode(QString(1, QChar(0)), {}));
        QVERIFY_THROWS_EXCEPTION(Problem, encode(QString(1, QChar(0xd800)), {}));
        QVERIFY_THROWS_EXCEPTION(Problem, decode(QString(QChar::ParagraphSeparator).toUtf8()));
        QRandomGenerator random(192);
        for (int i = 0; i < 200; i++) {
            QString text;
            for (int j = 0; j < i; j++)
                text.append(QChar(random.bounded(32, 8192)));
            text += "🙂\n\t";
            QCOMPARE(decode(text.toUtf8()).text, text);
        }
    }
    void metadata() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        const QString named = root.filePath("a");
        auto state = paths.state + "/session.json";
        auto config = paths.config + "/preferences.json";
        {
            Session s(paths);
            QVERIFY(!s.isDraft(named));
            QVERIFY(!s.isDraft(s.backup(named)));
            s.saveTabs({named}, named, {named});
            s.savePreferences("Light", {}, true);
        }
        for (auto path : {state, config}) {
            auto valid = QJsonDocument::fromJson(readFile(path).bytes).object();
            auto reject = [&](QString key, QJsonValue value) {
                auto doc = valid;
                doc.insert(key, value);
                store(path, readFile(path), QJsonDocument(doc).toJson());
                QVERIFY_THROWS_EXCEPTION(Problem, Session{paths});
            };
            reject("version", 2);
            reject("unknown", true);
            if (path == state) {
                reject("active", false);
                reject("active", "/missing");
                reject("tabs", false);
                for (auto item :
                     QStringList{"relative", "/a/../other", QString("/a") + QChar::Null, named})
                    reject("tabs", QJsonArray{named, item});
            } else {
                reject("theme", true);
                reject("wrap", "invalid");
                reject("fonts", false);
                reject("fonts", QJsonObject{{named, 42}});
            }
            store(path, readFile(path), QJsonDocument(valid).toJson());
        }
        QVERIFY(!chmod(QFile::encodeName(paths.data), 0755));
        QVERIFY_THROWS_EXCEPTION(Problem, Session{paths});
        auto desktop = Locations::desktop();
        QVERIFY(desktop.data.endsWith("/linux-notepad"));
        auto previous = qgetenv("XDG_STATE_HOME");
        qputenv("XDG_STATE_HOME", "relative");
        auto fallback = Locations::desktop();
        qputenv("XDG_STATE_HOME", previous);
        QCOMPARE(fallback.state, QDir::homePath() + "/.local/state/linux-notepad");
    }
    void session() {
        QTemporaryDir root;
        Locations paths{root.filePath("data"), root.filePath("state"), root.filePath("config")};
        QString draft;
        {
            Session session(paths);
            QVERIFY_THROWS_EXCEPTION(Problem, Session{paths});
            draft = session.draft();
            session.checkDestination(root.filePath("normal"));
            QVERIFY(QFile::link(draft, root.filePath("symbolic")));
            QVERIFY_THROWS_EXCEPTION(Problem, session.checkDestination(root.filePath("symbolic")));
            store(paths.data + "/unrelated.draft", {}, "unrelated");
            QVERIFY(session.isDraft(draft));
            session.saveTabs({draft}, draft, {});
            session.savePreferences("Paper", {{draft, "font"}}, false);
            auto orphan = session.draft();
            QCOMPARE(session.orphans(), QStringList{orphan});
            QVERIFY_THROWS_EXCEPTION(Problem, session.checkDestination(draft));
        }
        {
            Session next(paths);
            QCOMPARE(next.tabs, QStringList{draft});
            QCOMPARE(next.active, draft);
            QCOMPARE(next.theme, "Paper");
            QCOMPARE(next.fonts.value(draft), "font");
            QVERIFY(!next.wrap);
        }
        auto state = paths.state + "/session.json";
        store(state, readFile(state), "{bad");
        QVERIFY_THROWS_EXCEPTION(Problem, Session{paths});
        QCOMPARE(readFile(state).bytes, "{bad");
    }
    void formats() {
        for (QByteArray data :
             {QByteArray("hello\r\nnext\r\n"), QByteArray("tabs\t\r"), QByteArray("à🙂\n  "),
              QByteArray::fromHex("fffe41000a00"), QByteArray::fromHex("feff0041"),
              QByteArray::fromHex("efbbbf61"), QByteArray::fromHex("efbbbf"),
              QByteArray::fromHex("fffe"), QByteArray{}}) {

            const auto doc = decode(data);
            QCOMPARE(encode(doc.text, doc.format), data);
        }
        for (QByteArray invalid :
             {QByteArray("\xff"), QByteArray("a\n\r\n"), QByteArray("a\r\nb\rc"), QByteArray(1, 0),
              QByteArray::fromHex("fffe41")})
            QVERIFY_THROWS_EXCEPTION(Problem, decode(invalid));
    }
    void saves() {
        QTemporaryDir root;
        const QString path = root.filePath("note λ");
        auto version = store(path, {}, "one");
        QCOMPARE(readFile(path), version);
        QVERIFY_THROWS_EXCEPTION(Problem, store(path, {}, "collision"));
        auto newer = store(path, version, "external");
        QVERIFY_THROWS_EXCEPTION(Problem, store(path, version, "stale"));
        QCOMPARE(readFile(path), newer);
        QVERIFY(QFile::link(path, root.filePath("link")));
        QVERIFY_THROWS_EXCEPTION(Problem, readFile(root.filePath("link")));
        QVERIFY_THROWS_EXCEPTION(Problem, readFile(root.path()));
    }
};
QTEST_MAIN(Checks)
#include "checks.moc"
