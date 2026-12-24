#pragma once
#include "markdown.h"
#include "page.h"
#include "search.h"
#include "session.h"
#include <QActionGroup>
#include <QMainWindow>
#include <QMenuBar>
#include <QPrinter>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>

class Window : public QMainWindow {
    Q_OBJECT
    Session session;
    Writer writer;
    QTabBar *tabs = new QTabBar;
    QStackedWidget *pages = new QStackedWidget;
    MarkdownPreview *preview = new MarkdownPreview;
    QToolButton *textMode = new QToolButton;
    QToolButton *markdownMode = new QToolButton;
    QActionGroup *editing = new QActionGroup(this);
    QMenuBar *commands = new QMenuBar;
    QLabel *position = new QLabel;
    QLabel *characters = new QLabel;
    QLabel *zoom = new QLabel;
    SearchBar *search = new SearchBar;
    QLabel *status = new QLabel;
    QLabel *details = new QLabel;
    QLabel *warning = new QLabel;
    QMenu *recent = nullptr;
    std::unique_ptr<QPrinter> printer;
    bool restoring = true;
    bool sessionSavePending = false;
    int untitled = 0;
    QStringList history;
    void menus();
    void setupTabs();
    QWidget *commandRow();
    void showMode(bool markdown);
    void editSource();
    void setupStatus();
    void themeMenu(QMenu *view);
    void applyTheme();
    QString draftTitle(const Page *page) const;
    void labelTab(int index, bool duplicate);
    void labels();
    void refresh();
    void report(const QString &message);
    void restore();
    void add(const QString &path);
    Page *at(int index) const;
    Page *existing(const QString &path) const;
    void writeSession(Page *omit);
    bool record(Page *omit = nullptr);
    void remember(const QString &path);
    bool saveAs();
    enum class CloseResult { Saved, Kept, Discarded, Cancelled };
    CloseResult saveForClose(Page *page);
    bool keepDraft(Page *page);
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
