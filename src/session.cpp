#include "session.h"
#include "app_name.h"
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUuid>
#include <sys/stat.h>
#include <unistd.h>

namespace {
QString location(const char *name, const QString &fallback) {
    QString path = qEnvironmentVariable(name);
    return QDir::cleanPath(QDir::isAbsolutePath(path) ? path : QDir::homePath() + fallback) +
           "/linux-notepad";
}
void secure(const QString &path) {
    QDir dir;
    const QByteArray name = QFile::encodeName(path);
    struct stat info{};
    if (!dir.mkpath(QFileInfo(path).absolutePath()) ||
        (::mkdir(name.constData(), 0700) && errno != EEXIST) || lstat(name.constData(), &info) ||
        !S_ISDIR(info.st_mode) || info.st_uid != getuid() || (info.st_mode & 0077))
        throw Problem{
            QObject::tr("Cannot use private storage at %1. Check its owner and permissions.")
                .arg(path)};
}
[[noreturn]] void invalid() {
    throw Problem{QObject::tr("Invalid or newer session or preferences. Preserve the original "
                              "files and check the recovery instructions.")};
}
QJsonObject load(const QString &path, std::optional<Version> &version, QStringList keys) {
    version = readFile(path);
    auto object = QJsonDocument::fromJson(version->bytes).object();
    keys.append("version");
    keys.sort();
    if (object.keys() != keys || object.value("version") != 1)
        invalid();
    return object;
}
QStringList pathsFrom(const QJsonValue &value) {
    if (!value.isArray())
        invalid();
    QStringList list;
    for (auto item : value.toArray()) {
        const auto path = item.toString();
        if (!QDir::isAbsolutePath(path) || path.contains(QChar::Null) ||
            QDir::cleanPath(path) != path || list.contains(path))
            invalid();
        list.append(path);
    }
    return list;
}
void commit(const QString &path, std::optional<Version> &version, const QByteArray &bytes) {
    try {
        version = store(path, version, bytes);
    } catch (const Unsynced &e) {
        version = e.replaced;
        throw;
    }
}
QByteArray json(QJsonObject object) {
    object.insert("version", 1);
    return QJsonDocument(object).toJson();
}
} // namespace
Locations Locations::desktop() {
    return {location("XDG_DATA_HOME", "/.local/share"), location("XDG_STATE_HOME", "/.local/state"),
            location("XDG_CONFIG_HOME", "/.config")};
}

Session::Session(Locations locations)
    : paths(std::move(locations)), lock(paths.state + "/session.lock") {
    for (const auto &dir : {paths.state, paths.data, paths.config})
        secure(dir);
    lock.setStaleLockTime(0);
    if (!lock.tryLock())
        throw Problem{QObject::tr("This session is locked. Check for another running copy of %1.")
                          .arg(editorName)};
    const QString state = paths.state + "/session.json";
    if (QFileInfo::exists(state)) {
        const auto data = load(state, stateVersion, {"tabs", "active", "recent"});
        tabs = pathsFrom(data["tabs"]);
        recent = pathsFrom(data["recent"]);
        active = data["active"].toString();
        if (!data["active"].isString() || (!active.isEmpty() && !tabs.contains(active)))
            invalid();
    }
    const QString config = paths.config + "/preferences.json";
    if (QFileInfo::exists(config)) {
        const auto data = load(config, configVersion, {"fonts", "theme", "wrap"});
        if (!data["wrap"].isBool() || !data["fonts"].isObject() || !data["theme"].isString())
            invalid();
        theme = data["theme"].toString();
        wrap = data["wrap"].toBool();
        auto styles = data["fonts"].toObject();
        for (auto it = styles.begin(); it != styles.end(); ++it) {
            if (!it.value().isString())
                invalid();
            fonts.insert(it.key(), it.value().toString());
        }
    }
}
void Session::saveTabs(const QStringList &order, const QString &selected,
                       const QStringList &history) {
    auto bytes = json({{"tabs", QJsonArray::fromStringList(order)},
                       {"active", selected},
                       {"recent", QJsonArray::fromStringList(history)}});
    commit(paths.state + "/session.json", stateVersion, bytes);
    tabs = order;
    active = selected;
    recent = history;
}
void Session::savePreferences(const QString &palette, const QMap<QString, QString> &styles,
                              bool wrapping) {
    QJsonObject obj;
    for (auto it = styles.begin(); it != styles.end(); ++it)
        obj.insert(it.key(), it.value());
    auto bytes = json({{"theme", palette}, {"fonts", obj}, {"wrap", wrapping}});
    commit(paths.config + "/preferences.json", configVersion, bytes);
    theme = palette;
    fonts = styles;
    wrap = wrapping;
}
QString Session::newDraftPath() const {
    return paths.data + "/" + QUuid::createUuid().toString(QUuid::Id128) + ".draft";
}
QString Session::draft(const QByteArray &bytes) const {
    auto path = newDraftPath();
    store(path, {}, bytes);
    return path;
}
QString Session::backup(const QString &path) const {
    return paths.data + "/" +
           QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex() + ".before";
}
bool Session::isDraft(const QString &path) const {
    static const QRegularExpression pattern("^[a-f0-9]{32}\\.draft\\z");
    const QFileInfo info(path);
    return info.path() == paths.data && pattern.match(info.fileName()).hasMatch();
}
QStringList Session::orphans() const {
    QStringList result;
    for (const auto &name :
         QDir(paths.data).entryList({"*.draft"}, QDir::Files | QDir::NoSymLinks)) {
        auto path = paths.data + "/" + name;
        if (isDraft(path) && !tabs.contains(path))
            result.append(path);
    }
    return result;
}
void Session::checkDestination(const QString &path) const {
    const QFileInfo info(path);
    const auto parent = info.dir().canonicalPath();
    for (const auto &dir : {paths.state, paths.data, paths.config}) {
        if (parent == QDir(dir).canonicalPath() || info.isSymLink())
            throw Problem{
                QObject::tr("Choose a file outside %1’s private storage, without symbolic links.")
                    .arg(editorName)};
    }
}
