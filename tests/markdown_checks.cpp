#include "markdown_checks.h"
#include "theme_names.h"
#include "window.h"
#include <QClipboard>
#include <QLayout>
#include <QMenu>
#include <QMessageBox>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextTable>
#include <QToolButton>
#include <QtTest>
#include <sys/inotify.h>
#include <unistd.h>

namespace {
struct Fixture {
    QTemporaryDir dir;
    Locations paths{dir.filePath("data"), dir.filePath("state"), dir.filePath("config")};
    Window window{paths};
    QToolButton *markdown = window.findChild<QToolButton *>("markdownMode");
    QToolButton *text = window.findChild<QToolButton *>("textMode");
    QTextEdit *preview = window.findChild<QTextEdit *>("markdownPreview");
    Fixture() {
        window.layout()->setSizeConstraint(QLayout::SetNoConstraint);
        window.show();
        QApplication::processEvents();
    }
};
const QString sample =
    "# Field notes\n\nA **quiet** walk by the sea.\n\n"
    "## Packing list\n\n- Notebook\n- Pencil\n\n> Meet at nine.\n\n"
    "```sh\necho hello\n```\n\n| Day | Place |\n| --- | --- |\n| Friday | Pier |\n";
} // namespace

void MarkdownChecks::switchViews() {
    Fixture f;
    auto &w = f.window;
    QVERIFY(f.markdown && f.text && f.preview);
    QVERIFY(QTest::qWaitForWindowActive(&w));
    QVERIFY(f.text->isChecked() && !f.preview->isVisible());
    for (auto *mode : {f.text, f.markdown}) {
        QVERIFY(!mode->icon().isNull());
        QCOMPARE(mode->toolButtonStyle(), Qt::ToolButtonIconOnly);
        QVERIFY(!mode->accessibleName().isEmpty() && mode->toolTip().contains("Ctrl+Shift+M"));
    }
    auto *page = w.current();
    page->insertPlainText(sample);
    QVERIFY(page->pending());
    page->selectAll();
    QTest::mouseClick(f.markdown, Qt::LeftButton);
    QVERIFY(f.preview->isVisible() && f.preview->hasFocus() && f.preview->isReadOnly());
    QVERIFY(!page->isVisible() && f.markdown->isChecked());
    auto *doc = f.preview->document();
    QCOMPARE(doc->firstBlock().text(), "Field notes");
    QCOMPARE(doc->firstBlock().blockFormat().headingLevel(), 1);
    QVERIFY(doc->find("quiet").charFormat().fontWeight() >= QFont::Bold);
    QWheelEvent wheel({10, 10}, {10, 10}, {}, {0, 120}, Qt::NoButton, Qt::ControlModifier,
                      Qt::NoScrollPhase, false);
    QApplication::sendEvent(f.preview->viewport(), &wheel);
    QCOMPARE(doc->defaultFont().family(), page->font().family());
    QCOMPARE(doc->defaultFont().pointSizeF(), page->font().pointSizeF());
    QVERIFY(doc->find("Notebook").currentList());
    QVERIFY(doc->find("Friday").currentTable());
    QVERIFY(doc->find("Day").charFormat().fontWeight() >= QFont::Bold);
    QVERIFY(doc->find("Day").currentTable());
    QCOMPARE(doc->find("Day").currentTable()->cellAt(0, 0).firstPosition(),
             doc->find("Day").selectionStart());
    QCOMPARE(doc->find("Day").blockFormat().topMargin(),
             doc->find("Place").blockFormat().topMargin());
    QVERIFY(f.preview->toPlainText().contains("echo hello"));
    int checked = 0;
    for (auto *action : w.findChildren<QAction *>()) {
        if (QStringList{"Cut", "Paste", "Undo", "Redo", "Delete", "Time and date"}.contains(
                action->text())) {
            QVERIFY(!action->isEnabled());
            ++checked;
        }
    }
    QCOMPARE(checked, 6);
    QTest::keyClicks(f.preview, "hidden");
    for (auto key : {Qt::Key_Z, Qt::Key_V, Qt::Key_X})
        QTest::keyClick(f.preview, key, Qt::ControlModifier);
    QTest::keyClick(f.preview, Qt::Key_Delete);
    QTest::keyClick(f.preview, Qt::Key_F5);
    QCOMPARE(page->content(), sample);
    QVERIFY(page->flush());
    QCOMPARE(readFile(page->path()).bytes, sample.toUtf8());
    for (const auto &theme : themeNames) {
        auto *action = w.findChild<QAction *>("theme-" + theme);
        QVERIFY2(action, qPrintable(theme));
        action->trigger();
        QApplication::processEvents();
        QCOMPARE(f.preview->palette().color(QPalette::Base), page->palette().color(QPalette::Base));
        if (qEnvironmentVariableIsSet("NOTEPAD_TEST_PREVIEWS"))
            QVERIFY(w.grab().save("build/Markdown-" + theme + ".png"));
    }
    QTest::keyClick(f.preview, Qt::Key_Equal, Qt::ControlModifier);
    QCOMPARE(page->zoom, 110);
    QCOMPARE(doc->defaultFont().pointSizeF(), page->font().pointSizeF());
    QTest::keyClick(f.preview, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(page->hasFocus() && f.text->isChecked());
    page->undo();
    QCOMPARE(page->content(), QString());
    page->redo();
    page->insertPlainText("**Updated**");
    f.markdown->click();
    QVERIFY(f.preview->toPlainText().contains("Updated"));
    QTest::keyClick(f.preview, Qt::Key_H, Qt::ControlModifier);
    QVERIFY(page->isVisible() && qobject_cast<QLineEdit *>(QApplication::focusWidget()));
    f.markdown->click();
    QVERIFY(f.preview->hasFocus());
    QVERIFY(!w.findChild<QLineEdit *>()->isVisible());
    QVERIFY(w.close());
}
void MarkdownChecks::tabsAndFiles() {
    Fixture f;
    QVERIFY(f.markdown && f.text && f.preview);
    auto &w = f.window;
    const auto file = f.dir.filePath("notes.md");
    auto bytes = QByteArray("\xef\xbb\xbf# Café  \r\n") + QByteArray("hi\r\n").repeated(150);
    const auto original = store(file, {}, bytes);
    w.openFile(file);
    auto *page = w.current();
    QVERIFY(f.text->isChecked());
    auto cursor = page->textCursor();
    cursor.setPosition(200);
    cursor.setPosition(208, QTextCursor::KeepAnchor);
    page->setTextCursor(cursor);
    page->verticalScrollBar()->setValue(35);
    const int scroll = page->verticalScrollBar()->value();
    QVERIFY(scroll > 0);
    f.markdown->click();
    QVERIFY(f.preview->toPlainText().startsWith("Café"));
    w.newTab();
    QVERIFY(f.text->isChecked());
    w.current()->insertPlainText("*Another*");
    f.markdown->click();
    QCOMPARE(f.preview->toPlainText(), "Another");
    auto *tabs = w.findChild<QTabBar *>();
    tabs->moveTab(2, 0);
    tabs->setCurrentIndex(1);
    QVERIFY(f.text->isChecked());
    tabs->setCurrentIndex(2);
    QVERIFY(f.markdown->isChecked() && f.preview->toPlainText().startsWith("Café"));
    f.text->click();
    QCOMPARE(page->textCursor().anchor(), 200);
    QCOMPARE(page->textCursor().position(), 208);
    QCOMPARE(page->verticalScrollBar()->value(), scroll);
    QVERIFY(!page->pending());
    QCOMPARE(readFile(file), original);
    QVERIFY(!QFileInfo::exists(page->backup()));
    const auto external = store(file, original, "other");
    page->moveCursor(QTextCursor::Start);
    page->insertPlainText("**local**");
    f.markdown->click();
    QVERIFY(!page->flush());
    QVERIFY(f.preview->toPlainText().contains("local"));
    QVERIFY(w.findChild<QLabel *>("warning")->isVisible());
    const auto copy = f.dir.filePath("copy.md");
    QVERIFY(w.saveTo(copy, {}));
    QCOMPARE(readFile(file), external);
    QCOMPARE(readFile(copy).bytes, bytes.insert(3, "**local**"));
    QVERIFY(w.close());
}
void MarkdownChecks::restoreSource() {
    QTemporaryDir dir;
    Locations paths{dir.filePath("data"), dir.filePath("state"), dir.filePath("config")};
    const QString source = "# A draft\n\n**Before** saving.\n";
    QString path;
    {
        Window w(paths);
        auto *page = w.current();
        path = page->path();
        page->insertPlainText(source);
        w.findChild<QToolButton *>("markdownMode")->click();
        QVERIFY(page->markdown);
        QVERIFY(w.close());
    }
    Window w(paths);
    auto *page = w.current();
    QCOMPARE(page->path(), path);
    QCOMPARE(page->content(), source);
    QVERIFY(!page->markdown);
    auto *button = w.findChild<QToolButton *>("markdownMode");
    button->click();
    const auto named = dir.filePath("note.md");
    QVERIFY(w.saveTo(named, {}));
    QCOMPARE(readFile(named).bytes, source.toUtf8());
    QVERIFY(page->markdown);
    QVERIFY(!QFileInfo::exists(path));
    auto *tabs = w.findChild<QTabBar *>();
    tabs->tabCloseRequested(0);
    QVERIFY(!w.current()->markdown && w.current()->content().isEmpty());
    QVERIFY(w.close());
}
void MarkdownChecks::inertContent() {
    Fixture f;
    QVERIFY(f.markdown && f.preview);
    const auto path = f.dir.filePath("local.png");
    QImage pixel(2, 2, QImage::Format_RGB32);
    pixel.fill(Qt::red);
    QVERIFY(pixel.save(path));
    QFile watcher;
    QVERIFY(watcher.open(inotify_init1(IN_NONBLOCK | IN_CLOEXEC), QIODevice::ReadOnly,
                         QFileDevice::AutoCloseHandle));
    QVERIFY(inotify_add_watch(watcher.handle(), QFile::encodeName(path).constData(), IN_OPEN) >= 0);
    const auto url = QUrl::fromLocalFile(path).toString();
    f.window.current()->insertPlainText(
        QString("![local picture](%1)![local picture](%1) ![remote](https://example.invalid/img) "
                "![](file:///nonexistent) ![embedded](data:image/png;base64,AAAA) "
                "[site](https://example.invalid)\n\n"
                "<img src='%1'> <b>plain</b>\n\n[broken](")
            .arg(url));
    f.markdown->click();
    auto *doc = f.preview->document();
    QVERIFY(f.preview->toPlainText().contains("local picturelocal picture"));
    // Some Qt readers omit images without alt text entirely.
    QVERIFY(!f.preview->toPlainText().contains("nonexistent"));
    QVERIFY(!doc->find("site").isNull());
    QVERIFY(doc->find("plain").charFormat().fontWeight() < QFont::Bold);
    for (auto b = doc->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            auto format = it.fragment().charFormat();
            QVERIFY(!format.isImageFormat() && !format.isAnchor());
            QVERIFY(format.anchorHref().isEmpty());
        }
    // Verify the document blocks even a direct resource request with a valid local URL.
    const auto image = doc->resource(QTextDocument::ImageResource, QUrl(url));
    QVERIFY(image.value<QImage>().isNull());
    QVERIFY(!f.preview->grab().isNull());
    if (QApplication::platformName() == "offscreen") {
        QTest::keyClick(f.preview, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(f.preview, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QApplication::clipboard()->text(), f.preview->toPlainText());
        QVERIFY(!QApplication::clipboard()->mimeData()->hasHtml());
    }
    QPrinter printer;
    printer.setOutputFileName(f.dir.filePath("preview.pdf"));
    f.preview->print(&printer);
    QVERIFY(QFileInfo(printer.outputFileName()).size() > 0);
    char events[4096];
    QCOMPARE(::read(watcher.handle(), events, sizeof events), -1);
    QCOMPARE(errno, EAGAIN);
    QVERIFY(f.window.close());
}
void MarkdownChecks::limits() {
    Fixture f;
    QVERIFY(f.markdown && f.text && f.preview);
    auto *page = f.window.current();
    page->setPlainText(QString("0123456789\n").repeated(25000));
    bool reported = false;
    QTimer::singleShot(0, &f.window, [&] {
        if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            reported = message->text().contains("Markdown");
            message->accept();
        }
    });
    f.markdown->click();
    QVERIFY(reported && f.text->isChecked() && page->isVisible());
    QCOMPARE(page->content().size(), 275000);
    page->setPlainText(QString("**entry** here.\n").repeated(480));
    f.markdown->click();
    QVERIFY(f.preview->isVisible());
    QCOMPARE(f.preview->toPlainText().count("entry here."), 480);
    QVERIFY(f.window.close());
}
