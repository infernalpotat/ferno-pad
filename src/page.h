#pragma once
#include "storage.h"
#include <QPlainTextEdit>
#include <QThread>
#include <QTimer>
#include <future>

// Serial executor for immutable snapshots. Stop after all tabs are drained.
class Writer {
    QThread thread;
    QObject *worker = new QObject;

  public:
    Writer();
    ~Writer();
    std::future<Version> submit(std::function<Version()> operation);
};

class Page : public QPlainTextEdit {
    Q_OBJECT
    Writer &writer;
    QString file, before;
    Version version;
    Format format;
    bool needsBackup = true;
    bool dirty = false;
    qsizetype count = 0;
    std::future<Version> saving;
    QTimer poll;
    QString failure;
    void schedule();
    void finish();

  public:
    Page(Writer &writer, QString file, QString backup);
    QString path() const {
        return file;
    }
    QString backup() const {
        return before;
    }
    Version lastSaved() const {
        return version;
    }
    qsizetype characters() const {
        return count;
    }
    QString content() const;
    QString encoding() const {
        return format.description();
    }
    QString error() const {
        return failure;
    }
    bool pending() const {
        return dirty || saving.valid();
    }
    // Drain outstanding writes. A failed write retains dirty text and suspends autosave.
    bool flush(bool retry = false);
    // Caller confirms an existing target before providing its expected version.
    void saveAs(const QString &destination, const std::optional<Version> &expected,
                const QString &backup);
    QFont baseFont;
    int zoom = 100;
    bool markdown = false;
    void applyFont();
  signals:
    void saveStateChanged();
};
