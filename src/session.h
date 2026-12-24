#pragma once
#include "storage.h"
#include <QLockFile>
#include <QMap>
#include <QStringList>
struct Locations {
    QString data, state, config;
    static Locations desktop();
};

// One lock owner per private session. Saves publish new metadata only after commit.
class Session {
    Locations paths;
    QLockFile lock;
    std::optional<Version> stateVersion, configVersion;

  public:
    explicit Session(Locations locations);
    QStringList tabs, recent;
    QString active, theme = "Light";
    QMap<QString, QString> fonts;
    bool wrap = true;

    // A candidate only. Create exclusively before adding it to the session.
    QString newDraftPath() const;
    // New drafts exist on disk before returning. Recovery copies never alias user files.
    QString draft(const QByteArray &bytes = {}) const;
    QString backup(const QString &path) const;
    bool isDraft(const QString &path) const;
    QStringList orphans() const;
    void checkDestination(const QString &path) const;
    void saveTabs(const QStringList &order, const QString &selected, const QStringList &history);
    void savePreferences(const QString &palette, const QMap<QString, QString> &styles,
                         bool wrapping);
};
