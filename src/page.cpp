#include "page.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QFontDatabase>

Writer::Writer() {
    worker->moveToThread(&thread);
    QObject::connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
    thread.start();
}
Writer::~Writer() {
    thread.quit();
    thread.wait();
}
std::future<Version> Writer::submit(std::function<Version()> operation) {
    auto task = std::make_shared<std::packaged_task<Version()>>(std::move(operation));
    auto result = task->get_future();
    QTimer::singleShot(0, worker, [task] { (*task)(); });
    return result;
}
namespace {
void preserve(const QString &before, const Version &original) {
    std::optional<Version> previous;
    if (QFileInfo::exists(before))
        previous = readFile(before);
    try {
        store(before, previous, original.bytes);
    } catch (const Unsynced &) {
        throw Problem{QCoreApplication::translate(
            "Page", "The disk did not confirm the recovery copy. Your original is unchanged. Retry "
                    "Save or use Save As.")};
    }
}
} // namespace
Page::Page(Writer &executor, QString path, QString backup)
    : writer(executor), file(std::move(path)), before(std::move(backup)), version(readFile(file)),
      baseFont(QFontDatabase::systemFont(QFontDatabase::FixedFont)) {
    baseFont.setPointSize(12);
    applyFont();
    setAccessibleName(QCoreApplication::translate("Page", "Document text"));
    auto decoded = decode(version.bytes);
    format = decoded.format;
    setPlainText(decoded.text);
    count = decoded.text.toUcs4().size();
    if (content() != decoded.text)
        throw Problem{QCoreApplication::translate(
            "Page", "The editor cannot preserve this text. Convert a separate copy first.")};
    document()->setDocumentMargin(22);
    setFrameStyle(QFrame::NoFrame);
    poll.setInterval(16);
    connect(&poll, &QTimer::timeout, this, [this] {
        if (saving.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            finish();
            schedule();
        }
    });
    connect(this, &QPlainTextEdit::textChanged, this, [this] {
        count = content().toUcs4().size();
        dirty = true;
        schedule();
    });
}
void Page::applyFont() {
    auto font = baseFont;
    font.setPointSizeF(qMax(1., baseFont.pointSizeF() * zoom / 100.));
    setFont(font);
    setTabStopDistance(QFontMetricsF(font).horizontalAdvance("    "));
}
QString Page::content() const {
    return document()->toRawText().replace(QChar::ParagraphSeparator, '\n');
}
void Page::schedule() {
    if (!dirty || saving.valid() || !failure.isEmpty())
        return;
    dirty = false;
    saving =
        writer.submit([path = file, original = version, backup = needsBackup ? before : QString(),
                       text = content(), style = format] {
            auto bytes = encode(text, style);
            if (!backup.isEmpty())
                preserve(backup, original);
            return store(path, original, bytes);
        });
    poll.start();
    emit saveStateChanged();
}
void Page::finish() {
    poll.stop();
    try {
        version = saving.get();
        needsBackup = false;
    } catch (const Unsynced &e) {
        version = e.replaced;
        needsBackup = false;
        failure = e.message;
        dirty = true;
    } catch (const Problem &problem) {
        failure = problem.message;
        dirty = true;
    }
    emit saveStateChanged();
}
bool Page::flush(bool retry) {
    if (retry)
        failure.clear();
    while (pending() && failure.isEmpty()) {
        schedule();
        finish();
    }
    return failure.isEmpty();
}
void Page::saveAs(const QString &destination, const std::optional<Version> &expected,
                  const QString &backup) {
    flush();
    auto bytes = encode(content(), format);
    if (expected) {
        decode(expected->bytes);
        preserve(backup, *expected);
    }
    version = store(destination, expected, bytes);
    file = destination;
    before = backup;
    needsBackup = !expected.has_value();
    dirty = false;
    failure.clear();
    emit saveStateChanged();
}
