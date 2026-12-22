#include "session.h"
#include "storage.h"
#include <QtTest>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>
namespace {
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
    Attributes
};
thread_local Fault fault = None;
} // namespace
extern "C" {
int __real_fsync(int fd);
int __wrap_fsync(int fd) {
    struct stat s{};
    fstat(fd, &s);
    if (fault == (S_ISDIR(s.st_mode) ? DirectorySync : DataSync)) {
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
ssize_t __real_flistxattr(int, char *, size_t);
ssize_t __wrap_flistxattr(int fd, char *list, size_t size) {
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
    void injectedFailures() {
        QTemporaryDir root;
        const QString path = root.filePath("data");
        auto original = store(path, {}, "initial");
        QVERIFY(!chmod(QFile::encodeName(root.path()), 0500));
        QVERIFY_THROWS_EXCEPTION(Problem, store(path, original, "failed"));
        QVERIFY(!chmod(QFile::encodeName(root.path()), 0700));
        for (auto failure :
             {DataSync, Read, Write, Verify, Mode, Group, Owner, Stat, Attributes, DirectorySync}) {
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
        for (QByteArray invalid : {QByteArray("\xff"), QByteArray("a\n\r\n"), QByteArray(1, 0),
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
