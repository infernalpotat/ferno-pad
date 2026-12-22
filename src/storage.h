#pragma once
#include <QByteArray>
#include <QString>
#include <QStringConverter>
#include <optional>

// Expected file or validation failure. The message is suitable for plain-text UI.
struct Problem {
    QString message;
};
struct Format {
    QStringConverter::Encoding codec = QStringConverter::Utf8;
    bool bom = false;
    QString newline = "\n";
    QString description() const;
};
struct Text {
    QString text;
    Format format;
};

// Reject inputs that cannot round-trip through a plain-text edit buffer.
Text decode(const QByteArray &bytes);
QByteArray encode(QString text, const Format &format);

// A content and identity snapshot used for optimistic concurrency checks.
struct Version {
    QByteArray bytes;
    quint64 device, inode;
    unsigned mode, group;
    bool operator==(const Version &) const = default;
};

// Replacement succeeded, but durability is uncertain. Reconcile before any retry.
struct Unsynced : Problem {
    Version replaced;
};
// Operations require regular local files and throw Problem on unsafe access.
// An absent expected version means create exclusively. Never truncate in place.
Version readFile(const QString &path);
Version store(const QString &path, const std::optional<Version> &expected, const QByteArray &bytes);
