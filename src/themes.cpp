#include "window.h"
#include <QActionGroup>
#include <QCoreApplication>
#include <QMenuBar>
#include <QPainter>
#include <QToolButton>

namespace {
struct Theme {
    QString name, canvas, surface, ink, muted, hover, border, accent;
};
const Theme themes[] = {
    {"Light", "#ffffff", "#f3f4f6", "#202124", "#4d5562", "#e6e9ed", "#d9dce1", "#00775b"},
    {"Charcoal", "#212121", "#171717", "#f2f2f2", "#c2c2c2", "#363636", "#454545", "#14775f"},
    {"Midnight", "#151c2d", "#101625", "#e4ecff", "#b0c1df", "#293752", "#364561", "#415fa5"},
    {"Forest", "#172622", "#101d19", "#e4f4e9", "#b3d2c2", "#294038", "#3a554a", "#237152"},
    {"Paper", "#fffaf0", "#f4ecdc", "#352d24", "#68543d", "#ebe0cd", "#daceb7", "#92532b"}};
QIcon swatch(const Theme &theme) {
    QPixmap pixmap(32, 32);
    pixmap.setDevicePixelRatio(2);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor("#858585"));
    painter.setBrush(QColor(theme.canvas));
    painter.drawEllipse(QRectF(1, 1, 14, 14));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(theme.accent));
    painter.drawEllipse(QRectF(4, 4, 8, 8));
    return QIcon(pixmap);
}
} // namespace
void Window::themeMenu(QMenu *view) {
    auto *menu = view->addMenu(QCoreApplication::translate("Window", "Theme"));
    auto *group = new QActionGroup(menu);
    auto *picker = new QToolButton;
    picker->setObjectName("themePicker");
    picker->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    picker->setPopupMode(QToolButton::InstantPopup);
    picker->setMenu(menu);
    picker->setAccessibleName(QCoreApplication::translate("Window", "Choose theme"));
    menuBar()->setCornerWidget(picker);
    for (const auto &theme : themes) {
        auto *item = menu->addAction(swatch(theme), theme.name);
        item->setObjectName("theme-" + theme.name);
        item->setCheckable(true);
        group->addAction(item);
        connect(item, &QAction::triggered, this, [this, name = theme.name] {
            preferences(name, session.wrap, session.fonts);
            applyTheme();
        });
    }
    applyTheme();
}
void Window::applyTheme() {
    const auto *chosen = &themes[0];
    for (const auto &theme : themes)
        if (theme.name == session.theme)
            chosen = &theme;
    const auto &t = *chosen;
    auto *picker = findChild<QToolButton *>("themePicker");
    picker->setIcon(swatch(t));
    picker->setText(t.name);
    findChild<QAction *>("theme-" + t.name)->setChecked(true);
    QPalette colors = palette();
    for (auto role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText})
        colors.setColor(role, QColor(t.ink));
    for (auto role : {QPalette::Window, QPalette::Button, QPalette::ToolTipBase})
        colors.setColor(role, QColor(t.surface));
    colors.setColor(QPalette::Light, QColor(t.surface));
    colors.setColor(QPalette::Base, QColor(t.canvas));
    colors.setColor(QPalette::PlaceholderText, QColor(t.muted));
    colors.setColor(QPalette::Highlight, QColor(t.accent));
    colors.setColor(QPalette::HighlightedText, Qt::white);
    setPalette(colors);
    setStyleSheet(QString(R"(
QMainWindow,QMenuBar,QTabBar,QStatusBar { background:%1; color:%3; }
QMenuBar {padding:4px 6px;border-bottom:1px solid %1;}
QMenuBar::item {padding:5px 10px; border-radius:6px;}
QMenuBar::item:selected,QToolButton:hover,QPushButton:hover,QTabBar::tab:!selected:hover {background:%5;}
QMenu {background:%2;color:%3;border:1px solid %6;padding:5px;}
QMenu::item {padding:6px 28px;border-radius:5px;}
QMenu::item:selected {background:%5;}
QMenu::item:disabled {color:%4;}
QMenu::separator {height:1px;background:%6;margin:5px;}
QTabWidget::pane {border:0;background:%2;}
QTabBar::tab {background:%1;color:%4;padding:9px 14px;min-width:7em;margin:2px 2px 0px 2px;border-top-left-radius:9px;border-top-right-radius:9px;}
QTabBar::tab:selected {background:%2;color:%3;font-weight:600;}
QTabBar:focus::tab:selected {border-top:2px solid %7;}
QToolButton,QPushButton {background:%1;color:%3;border:1px solid transparent;border-radius:6px;padding:5px 9px;}
QPushButton {background:%2;border-color:%6;}
QToolButton#closeTab {background:transparent;color:%4;font-size:13pt;padding:0;min-width:20px;min-height:20px;}
QToolButton#closeTab:hover {background:%5;color:%3;}
QToolButton#newTab {font-size:18pt;padding:0 9px;margin:2px 6px;}
QToolButton#themePicker {padding-right:17px;margin-right:8px;}
QToolButton:focus,QPushButton:focus,QLineEdit:focus {border:1px solid %7;}
QPlainTextEdit {background:%2;color:%3;selection-background-color:%7;selection-color:white;}
QLineEdit {padding:6px 9px;background:%2;color:%3;border:1px solid %6;border-radius:7px;}
QStatusBar {border-top:1px solid %6;padding:4px 10px;}
QStatusBar::item {border:0;}
QStatusBar QLabel {color:%4;}
QLabel#warning {background:#fff0d5;color:#612a08;padding:8px;}
)")
                      .arg(t.surface, t.canvas, t.ink, t.muted, t.hover, t.border, t.accent));
}
