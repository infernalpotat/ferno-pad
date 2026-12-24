#include "storage.h"
#include "app_name.h"
#include <QDir>
#include <QTemporaryFile>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace {
struct Handle {
    int fd;
    explicit Handle(int descriptor) : fd(descriptor) {}
    Handle(const Handle &) = delete;
    ~Handle() {
        if (fd >= 0)
            ::close(fd);
    }
};
[[noreturn]] void failed() {
    const int code = errno;
    throw Problem{
        QObject::tr(
            "File operation failed (%1). Check permissions and available space, or use Save As.")
            .arg(QString::fromLocal8Bit(strerror(code)))};
}
// The document portal synthesizes this attribute on every file, including staging
// files. Match the open descriptor's mount, never a path prefix or attribute value.
bool replaceableMetadata(int fd) {
    constexpr char marker[] = "user.document-portal.host-path";
    char names[sizeof(marker)]{};
    const auto length = flistxattr(fd, names, sizeof(names));
    if (length == 0)
        return true;
    if (length != sizeof(marker) || std::memcmp(names, marker, sizeof(marker)) != 0)
        return false;
    struct statx info{};
    if (statx(fd, "", AT_EMPTY_PATH, STATX_MNT_ID, &info) != 0 || !(info.stx_mask & STATX_MNT_ID))
        return false;
    const auto id = QByteArray::number(info.stx_mnt_id) + ' ';
    QFile mounts("/proc/self/mountinfo");
    if (!mounts.open(QIODevice::ReadOnly))
        return false;
    for (auto line = mounts.readLine(); !line.isEmpty(); line = mounts.readLine())
        if (line.startsWith(id))
            return line.contains(" - fuse.portal ");
    return false;
}
Version inspect(int fd, bool replacing = false) {
    struct stat s{};
    if (fd < 0 || fstat(fd, &s))
        failed();
    if (!S_ISREG(s.st_mode) || s.st_nlink != 1)
        throw Problem{QObject::tr("Choose a regular file without extra hard links.")};
    if (replacing && (s.st_uid != getuid() || !(s.st_mode & S_IWUSR) || (s.st_mode & 07000) ||
                      !replaceableMetadata(fd)))
        throw Problem{QObject::tr(
            "This file is protected or has special metadata. Use Save As to keep both copies.")};
    return {{}, s.st_dev, s.st_ino, s.st_mode, s.st_gid};
}
QByteArray contents(int fd) {
    QByteArray bytes;
    char buffer[65536];
    while (true) {
        ssize_t count = ::read(fd, buffer, sizeof buffer);
        if (count < 0)
            failed();
        if (count == 0)
            return bytes;
        bytes.append(buffer, count);
    }
}
} // namespace
Version readFile(const QString &path) {
    Handle input(::open(QFile::encodeName(path).constData(),
                        O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    auto file = inspect(input.fd);
    file.bytes = contents(input.fd);
    return file;
}
Version store(const QString &path, const std::optional<Version> &expected,
              const QByteArray &bytes) {
    const QString parent = QFileInfo(path).absolutePath();
    Handle dir(::open(QFile::encodeName(parent).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (dir.fd < 0)
        failed();
    const auto verifyTarget = [&] {
        if (expected && readFile(path) != *expected)
            throw Problem{
                QObject::tr(
                    "This file changed outside %1. Use Save As to keep your edits separately.")
                    .arg(editorName)};
    };
    if (expected && bytes == expected->bytes) {
        verifyTarget();
        if (fsync(dir.fd))
            failed();
        return *expected;
    }
    const QByteArray target = QFile::encodeName(path);
    QTemporaryFile temp(parent + "/.notepad-XXXXXX");
    if (!temp.open())
        throw Problem{
            QObject::tr("Cannot stage this save. Check space and directory permissions. %1")
                .arg(temp.errorString())};
    const QString staged = temp.fileName();
    if (staged.isEmpty())
        failed();
    const int fd = temp.handle();
    if (::write(fd, bytes.constData(), bytes.size()) != bytes.size())
        throw Problem{QObject::tr("Incomplete write. Check disk space or use Save As.")};

    if (::lseek(fd, 0, SEEK_SET) < 0 || contents(fd) != bytes)
        throw Problem{QObject::tr("Save verification failed. The original is unchanged.")};

    verifyTarget();
    if (expected) {
        Handle original(::open(target.constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
        inspect(original.fd, true);
        if (fchown(fd, -1, expected->group) || fchmod(fd, expected->mode & 0777))
            failed();
    }
    if (fsync(fd))
        failed();
    auto next = inspect(fd, true);
    next.bytes = bytes;
    verifyTarget();
    if (::renameat2(dir.fd, QFileInfo(staged).fileName().toLocal8Bit().constData(), dir.fd,
                    QFileInfo(path).fileName().toLocal8Bit().constData(),
                    expected ? 0 : RENAME_NOREPLACE))
        failed();
    temp.setAutoRemove(false);
    if (fsync(dir.fd))
        throw Unsynced{{QObject::tr("The file was replaced but the disk did not confirm it. Check "
                                    "the file and save a separate copy.")},
                       next};
    return next;
}
