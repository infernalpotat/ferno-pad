#include "app_name.h"
#include "title_strip.h"
#include "window.h"
#include <QButtonGroup>
#include <QCoreApplication>
#include <QFileInfo>
#include <QShortcut>
#include <QStatusBar>
#include <QTextBlock>
#include <QToolButton>
#include <QVBoxLayout>

Window::Window(Locations locations) : session(std::move(locations)), history(session.recent) {
    setWindowFlag(Qt::FramelessWindowHint);
    resize(980, 600);
    auto *panel = new QWidget;
    setCentralWidget(panel);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    warning->setTextFormat(Qt::PlainText);
    warning->setWordWrap(true);
    warning->setObjectName("warning");
    warning->hide();
    auto *plus = new QToolButton;
    plus->setObjectName("newTab");
    plus->setText("+");
    plus->setToolTip(QCoreApplication::translate("Window", "New tab (Ctrl+T)"));
    plus->setAccessibleName(QCoreApplication::translate("Window", "New tab"));
    auto *strip = new TitleStrip(panel, tabs, plus);
    layout->addWidget(strip);
    layout->addWidget(commandRow());
    layout->addWidget(warning);
    layout->addWidget(search);
    layout->addWidget(pages, 1);
    layout->addWidget(preview, 1);
    preview->hide();
    connect(plus, &QToolButton::clicked, this, &Window::newTab);
    auto labelFont = font();
    if (labelFont.pointSizeF() > 0) {
        labelFont.setPointSizeF(labelFont.pointSizeF() + 1);
        commands->setFont(labelFont);
        tabs->setFont(labelFont);
    }
    setupTabs();
    setupStatus();
    menus();
    restore();
    connect(tabs, &QTabBar::currentChanged, this, [this] { record(); });
    connect(tabs, &QTabBar::tabMoved, this, [this] { record(); });
}
void Window::setupTabs() {
    tabs->setMovable(true);
    tabs->setDrawBase(false);
    tabs->setDocumentMode(true);
    tabs->setExpanding(false);
    tabs->setUsesScrollButtons(true);
    tabs->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    tabs->setElideMode(Qt::ElideMiddle);
    tabs->setAccessibleName(QCoreApplication::translate("Window", "Documents"));
    connect(tabs, &QTabBar::tabCloseRequested, this, &Window::closeTab);
    // Keep the page order in sync before session observers see a reordered tab.
    connect(tabs, &QTabBar::tabMoved, this, [this](int from, int to) {
        auto *moved = pages->widget(from);
        pages->removeWidget(moved);
        pages->insertWidget(to, moved);
        pages->setCurrentIndex(tabs->currentIndex());
    });
    connect(tabs, &QTabBar::currentChanged, this, [this](int index) {
        pages->setCurrentIndex(index);
        search->attach(current());
        if (current())
            showMode(current()->markdown);
    });
    auto cycle = [this](int step) {
        const int n = tabs->count();
        if (n > 1)
            tabs->setCurrentIndex((tabs->currentIndex() + step + n) % n);
    };
    new QShortcut(QKeySequence("Ctrl+Tab"), this, [cycle] { cycle(1); });
    new QShortcut(QKeySequence("Ctrl+Shift+Tab"), this, [cycle] { cycle(-1); });
}
void Window::setupStatus() {
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(position);
    statusBar()->addWidget(characters);
    statusBar()->addWidget(status, 1);
    statusBar()->addPermanentWidget(zoom);
    statusBar()->addPermanentWidget(details);
    status->setObjectName("saveState");
    position->setObjectName("position");
    characters->setObjectName("characters");
    for (auto *item : {characters, status, zoom, details})
        item->setProperty("divider", true);
}
QString Window::draftTitle(const Page *page) const {
    const auto line = page->document()->firstBlock().text().trimmed();
    if (line.isEmpty())
        return page->windowTitle();
    // Bound long lines in the close prompt as well as the tab.
    const auto metrics = tabs->fontMetrics();
    return metrics.elidedText(line, Qt::ElideRight, 32 * metrics.height());
}
void Window::labelTab(int index, bool duplicate) {
    auto *page = at(index);
    QString label = page->windowTitle();
    if (page->backup().isEmpty())
        label = draftTitle(page);
    else if (duplicate)
        label += " — " + QFileInfo(page->path()).absolutePath();
    if (!page->error().isEmpty())
        label.prepend("! ");
    tabs->setTabText(index, label.replace("&", "&&"));
}
void Window::labels() {
    QHash<QString, int> counts;
    for (int i = 0; i < tabs->count(); i++)
        ++counts[at(i)->windowTitle()];
    for (int i = 0; i < tabs->count(); i++) {
        auto *p = at(i);
        labelTab(i, counts.value(p->windowTitle()) > 1);
        tabs->setTabToolTip(i, p->backup().isEmpty()
                                   ? QCoreApplication::translate("Window", "Private draft")
                                   : p->path().toHtmlEscaped());
    }
}
void Window::refresh() {
    auto *page = current();
    if (!page)
        return;
    setWindowTitle(
        QCoreApplication::translate("Window", "%1 — %2").arg(page->windowTitle(), editorName));
    warning->setVisible(!page->error().isEmpty());
    warning->setText(QCoreApplication::translate("Window", "Not saved. %1").arg(page->error()));
    auto cursor = page->textCursor();
    const QString state =
        !page->error().isEmpty()   ? QCoreApplication::translate("Window", "Not saved")
        : page->pending()          ? QCoreApplication::translate("Window", "Saving…")
        : page->backup().isEmpty() ? QCoreApplication::translate("Window", "Draft saved")
                                   : QCoreApplication::translate("Window", "Saved");
    position->setVisible(!page->markdown);
    position->setText(
        QCoreApplication::translate("Window", "Ln %1, Col %2")
            .arg(cursor.blockNumber() + 1)
            .arg(cursor.block().text().left(cursor.positionInBlock()).toUcs4().size() + 1));
    characters->setText(
        QCoreApplication::translate("Window", "%1 characters").arg(page->characters()));
    status->setText(state);
    zoom->setText(QCoreApplication::translate("Window", "%1%").arg(page->zoom));
    details->setText(page->encoding());
}

QWidget *Window::commandRow() {
    auto *row = new QWidget;
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 10, 0);
    layout->setSpacing(2);
    layout->addWidget(commands, 1);
    auto *group = new QButtonGroup(row);
    textMode->setObjectName("textMode");
    textMode->setAccessibleName(QCoreApplication::translate("Window", "Text"));
    textMode->setToolTip(QCoreApplication::translate("Window", "Edit plain text (Ctrl+Shift+M)"));
    markdownMode->setObjectName("markdownMode");
    markdownMode->setAccessibleName(QCoreApplication::translate("Window", "Markdown preview"));
    markdownMode->setToolTip(
        QCoreApplication::translate("Window", "Preview Markdown (Ctrl+Shift+M)"));
    for (auto *button : {textMode, markdownMode}) {
        button->setProperty("mode", true);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIconSize(QSize(24, 20));
        button->setCheckable(true);
        button->setFocusPolicy(Qt::StrongFocus);
        group->addButton(button);
        layout->addWidget(button);
    }
    connect(group, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
        const bool markdown = button == markdownMode;
        if (markdown != current()->markdown)
            showMode(markdown);
        else if (markdown)
            preview->setFocus();
        else
            current()->setFocus();
    });
    new QShortcut(QKeySequence("Ctrl+Shift+M"), this, [this] { showMode(!current()->markdown); });
    return row;
}

void Window::editSource() {
    if (current()->markdown)
        showMode(false);
}

void Window::showMode(bool markdown) {
    auto *page = current();
    if (markdown) {
        const auto reason = preview->render(*page->document(), page->font());
        if (!reason.isEmpty()) {
            report(reason);
            markdown = false;
        }
    }
    page->markdown = markdown;
    (markdown ? markdownMode : textMode)->setChecked(true);
    editing->setEnabled(!markdown);
    if (markdown)
        search->hide();
    pages->setVisible(!markdown);
    preview->setVisible(markdown);
    if (markdown)
        preview->setFocus();
    else {
        preview->clear();
        page->setFocus();
    }
    refresh();
}
