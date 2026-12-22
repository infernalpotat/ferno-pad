#pragma once
#include "page.h"
#include "search.h"
#include "session.h"
#include <QMainWindow>
#include <QPrinter>
#include <QTabWidget>

class Window : public QMainWindow {
    Q_OBJECT
    Session session;
    Writer writer;
    QTabWidget *tabs = new QTabWidget;
    SearchBar *search = new SearchBar;
    QLabel *status = new QLabel;
    QLabel *details = new QLabel;
    QLabel *warning = new QLabel;
    QMenu *recent = nullptr;
    std::unique_ptr<QPrinter> printer;
    bool restoring = true;
    int untitled = 0;
    QStringList history;
    void menus();
    void themeMenu(QMenu *view);
    void applyTheme();
    void labels();
    void refresh();
    void report(const QString &message);
    void restore();
    void add(const QString &path);
    Page *at(int index) const;
    Page *existing(const QString &path) const;
    bool record(Page *omit = nullptr);
    void remember(const QString &path);
    void saveAs();
    void retireDraft(const QString &path, const Version &expected);
    void closeTab(int index);
    bool saveAll(bool retry);
    void recover();
    void preferences(const QString &theme, bool wrap, const QMap<QString, QString> &fonts);
    void changeZoom(int value);
    void printDocument(bool setup);

  protected:
    void closeEvent(QCloseEvent *event) override;

  public:
    explicit Window(Locations locations);
    Page *current() const;
    void newTab();
    void openFile(const QString &path);
    // Store an explicitly chosen destination and switch the active page on success.
    bool saveTo(const QString &path, const std::optional<Version> &expected);
};
