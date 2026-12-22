#include "window.h"
#include <QActionGroup>
#include <QCoreApplication>
#include <QMenuBar>
#include <QPainter>
#include <QToolButton>

namespace {
struct Theme {
    QString name, canvas, surface, ink, muted, hover, border, accent, title;
};
const Theme themes[] = {{"Light", "#ffffff", "#f3f4f6", "#202124", "#4d5562", "#e6e9ed", "#d9dce1",
                         "#00775b", "#e5e9ee"},
                        {"Charcoal", "#262626", "#1c2229", "#f2f2f2", "#c2c2c2", "#363636",
                         "#454545", "#14775f", "#07121e"},
                        {"Midnight", "#151c2d", "#101625", "#e4ecff", "#b0c1df", "#293752",
                         "#364561", "#415fa5", "#0a1020"},
                        {"Forest", "#172622", "#101d19", "#e4f4e9", "#b3d2c2", "#294038", "#3a554a",
                         "#237152", "#091713"},
                        {"Paper", "#fffaf0", "#f4ecdc", "#352d24", "#68543d", "#ebe0cd", "#daceb7",
                         "#92532b", "#e8ddc8"}};
QIcon gearIcon(const QColor &ink) {
    QPixmap pixels(44, 44);
    pixels.setDevicePixelRatio(2);
    pixels.fill(Qt::transparent);
    QPainter p(&pixels);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(11, 11);
    p.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPolygonF outline;
    for (int i = 0; i < 8; i++) {
        for (QPointF point : QPolygonF{{-2.25, -6.5}, {-1.4, -8.5}, {1.4, -8.5}, {2.25, -6.5}})
            outline.append(QTransform().rotate(45 * i).map(point));
    }
    p.drawPolygon(outline);
    p.drawEllipse(QPointF(), 2.8, 2.8);
    return QIcon(pixels);
}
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
    picker->setToolButtonStyle(Qt::ToolButtonIconOnly);
    picker->setPopupMode(QToolButton::InstantPopup);
    picker->setMenu(view);
    picker->setIconSize(QSize(21, 21));
    picker->setAccessibleName(QCoreApplication::translate("Window", "Appearance settings"));
    commands->setCornerWidget(picker);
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
    picker->setIcon(gearIcon(QColor(t.ink)));
    picker->setToolTip(
        QCoreApplication::translate("Window", "Appearance settings (%1)").arg(t.name));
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
    setStyleSheet(
        QString(R"(
QMainWindow,QMenuBar,QStatusBar {background:%1; color:%3;}
QWidget#titleStrip,QTabBar {background:%8; color:%3;}
QMenuBar {padding:2px 6px;border:none;}
QMenuBar::item {padding:6px 11px; border-radius:5px;}
QMenuBar::item:selected,QPushButton:hover {background:%5;}
QMenu {background:%2;color:%3;border:1px solid %6;padding:5px;}
QMenu::item {padding:6px 28px;border-radius:5px;}
QMenu::item:selected {background:%5;}
QMenu::item:disabled {color:%4;}
QMenu::separator {height:1px;background:%6;margin:5px;}
QTabBar::tab {background:transparent;color:%4;padding:5px 11px;min-width:11em;max-width:15em;margin:7px 1px 0 1px;border-top-left-radius:8px;border-top-right-radius:8px;}
QTabBar::tab:!selected:hover {background:%5;}
QTabBar::tab:selected {background:%1;color:%3;font-weight:600;}
QTabBar::tab:selected:focus {border-bottom:2px solid %7;}
QToolButton,QPushButton {background:transparent;color:%3;border:1px solid transparent;border-radius:5px;padding:0;}
QPushButton {background:%2;border-color:%6;padding:5px 10px;}
QToolButton#closeTab {color:%4;font-size:13pt;min-width:24px;min-height:24px;}
QToolButton#newTab {font-size:16pt;min-width:32px;min-height:30px;margin:5px 6px;}
QToolButton#themePicker {min-width:34px;min-height:29px;margin-right:6px;}
QToolButton#themePicker::menu-indicator {image:none;width:0;}
QToolButton[caption="true"] {border-radius:0;}
QToolButton:hover {background:%5;color:%3;}
QToolButton#closeWindow:hover {background:#c42b35;}
QToolButton:focus,QPushButton:focus,QLineEdit:focus {border:1px solid %7;}
QTabBar QToolButton#ScrollLeft,QTabBar QToolButton#ScrollRight {background:%8;}
QPlainTextEdit {background:%2;color:%3;selection-background-color:%7;selection-color:white;}
QLineEdit {padding:6px 9px;background:%2;color:%3;border:1px solid %6;border-radius:7px;}
QStatusBar {border-top:1px solid %6;min-height:30px;}
QStatusBar::item {border:0;}
QStatusBar QLabel {color:%4;padding:0 13px;}
QStatusBar QLabel[divider="true"] {border-left:1px solid %6;}
QLabel#warning {background:#fff0d5;color:#612a08;padding:8px;}
)")
            .arg(t.surface, t.canvas, t.ink, t.muted, t.hover, t.border, t.accent, t.title));
}
