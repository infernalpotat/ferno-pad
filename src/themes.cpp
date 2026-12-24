#include "window.h"
#include <QActionGroup>
#include <QCoreApplication>
#include <QMenu>
#include <QPainter>

namespace {
struct Theme {
    QString name, canvas, surface, ink, muted, hover, border, accent, title;
};
const Theme themes[] = {
    {"Light", "#ffffff", "#f3f4f6", "#202124", "#4d5562", "#e6e9ed", "#d9dce1", "#00775b",
     "#e5e9ee"},
    {"Paper", "#fffaf0", "#f4ecdc", "#352d24", "#68543d", "#ebe0cd", "#daceb7", "#92532b",
     "#e8ddc8"},
    {"Lavender", "#f8f5ff", "#eee9fb", "#302445", "#60527b", "#e4dcf8", "#d1c5e9", "#6b46b4",
     "#e3dcf5"},
    {"Sea Glass", "#edfbf8", "#dcf3ef", "#123a36", "#386660", "#c8eae3", "#b2d9d1", "#006e63",
     "#cdeae5"},
    {"Rose", "#fff5f7", "#fbe7ed", "#472335", "#794659", "#f7d7e1", "#ecbfce", "#ae335c",
     "#f4d6e0"},
    {"Sky", "#f1f8ff", "#e1effc", "#142e4c", "#3b5b78", "#cde4fb", "#b8d5ed", "#1763ac", "#d1e5f8"},
    {"Sage", "#f6faec", "#eaf0dd", "#27351c", "#536440", "#dce8c8", "#c9d6b6", "#50722a",
     "#dfe8ce"},

    {"Charcoal", "#262626", "#1c2229", "#f2f2f2", "#c2c2c2", "#363636", "#454545", "#14775f",
     "#07121e"},
    {"Midnight", "#151c2d", "#101625", "#e4ecff", "#b0c1df", "#293752", "#364561", "#415fa5",
     "#0a1020"},
    {"Forest", "#172622", "#101d19", "#e4f4e9", "#b3d2c2", "#294038", "#3a554a", "#237152",
     "#091713"},
    {"Plum", "#291c30", "#201525", "#f8eafa", "#d8b7df", "#422c4d", "#573a61", "#a54998",
     "#190f1e"},
    {"Espresso", "#2c231e", "#221a16", "#f7ebd8", "#d4bda5", "#453730", "#5d493b", "#9f5e32",
     "#1a130f"},
    {"Ember", "#271918", "#1f1312", "#ffebe3", "#e9bcb0", "#462925", "#643a32", "#b84a2a",
     "#160d0c"},
    {"Deep Ocean", "#08242d", "#061a22", "#d9f8ff", "#97cfdb", "#113e4a", "#23525f", "#007c91",
     "#031219"},
    {"OLED Black", "#000000", "#090909", "#f5f5f5", "#bcbcbc", "#212121", "#393939", "#316fcc",
     "#111111"},
};
QIcon modeIcon(const QColor &ink, bool markdown) {
    QIcon icon;
    for (auto state : {QIcon::Off, QIcon::On}) {
        QPixmap pixmap(72, 60);
        pixmap.setDevicePixelRatio(3);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor color = state == QIcon::On ? QColor(Qt::white) : ink;
        painter.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (markdown) {
            painter.drawRoundedRect(QRectF(1.5, 3, 21, 14), 2, 2);
            painter.drawPolyline(QPolygonF{{5, 13}, {5, 7}, {8, 11}, {11, 7}, {11, 13}});
            painter.drawLine(16, 7, 16, 13);
            painter.drawPolyline(QPolygonF{{13.5, 10.5}, {16, 13}, {18.5, 10.5}});
        } else {
            for (int y : {4, 8, 12, 16})
                painter.drawLine(4, y, y == 16 ? 14 : 20, y);
        }
        painter.end();
        icon.addPixmap(pixmap, QIcon::Normal, state);
        icon.addPixmap(pixmap, QIcon::Active, state);
    }
    return icon;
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
    findChild<QAction *>("theme-" + t.name)->setChecked(true);
    textMode->setIcon(modeIcon(QColor(t.ink), false));
    markdownMode->setIcon(modeIcon(QColor(t.ink), true));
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
QMenuBar#commands {padding:2px 6px;border:none;}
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
QToolButton[caption="true"] {border-radius:0;}
QToolButton:hover {background:%5;color:%3;}
QToolButton#closeWindow:hover {background:#c42b35;}
QToolButton:focus,QPushButton:focus,QLineEdit:focus {border:1px solid %7;}
QTabBar QToolButton#ScrollLeft,QTabBar QToolButton#ScrollRight {background:%8;}
QToolButton[mode="true"] {padding:3px 6px;color:%4;border-radius:5px;}
QToolButton[mode="true"]:hover {background:%5;color:%3;}
QToolButton[mode="true"]:checked {background:%7;color:white;font-weight:600;}
QToolButton[mode="true"]:focus {border:1px solid %3;}
QPlainTextEdit,QTextEdit {background:%2;color:%3;selection-background-color:%7;selection-color:white;}
QLineEdit {padding:6px 9px;background:%2;color:%3;border:1px solid %6;border-radius:7px;}
QStatusBar {border:none;min-height:30px;}
QStatusBar::item {border:0;}
QStatusBar QLabel {color:%4;padding:0 13px;}
QStatusBar QLabel[divider="true"] {border-left:1px solid %6;}
QLabel#warning {background:#fff0d5;color:#612a08;padding:8px;}
)")
            .arg(t.surface, t.canvas, t.ink, t.muted, t.hover, t.border, t.accent, t.title));
}
