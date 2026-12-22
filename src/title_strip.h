#pragma once
#include <QWidget>

class QTabBar;
class QToolButton;
class ResizeHandle;

// The window manager owns interactive movement and resizing. The strip only
// starts those gestures and keeps the controls aligned with the window state.
class TitleStrip final : public QWidget {
    QToolButton *maximize;
    QList<ResizeHandle *> handles;
    void syncFrame();
    void toggleMaximized();

  protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

  public:
    TitleStrip(QWidget *panel, QTabBar *tabs, QToolButton *add);
};
