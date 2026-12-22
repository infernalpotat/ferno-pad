#include "title_strip.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QTabBar>
#include <QToolButton>
#include <QWindow>

namespace {
enum class Control { Minimize, Maximize, Restore, Close };
class CaptionButton final : public QToolButton {
    Control control;

  public:
    CaptionButton(const QString &name, Control type, const QString &label) : control(type) {
        setObjectName(name);
        setProperty("caption", true);
        setAccessibleName(label);
        setToolTip(label);
        setFixedSize(46, 36);
    }
    void paintEvent(QPaintEvent *event) override {
        QToolButton::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2 + .5, height() / 2 + .5);
        QColor ink = palette().buttonText().color();
        if (control == Control::Close && underMouse())
            ink = Qt::white;
        p.setPen(QPen(ink, 1.2));
        switch (control == Control::Maximize && window()->isMaximized() ? Control::Restore
                                                                        : control) {
        case Control::Minimize:
            p.drawLine(-5, 0, 5, 0);
            break;
        case Control::Maximize:
            p.drawRoundedRect(QRectF(-5, -5, 10, 10), 1, 1);
            break;
        case Control::Restore:
            p.drawRoundedRect(QRectF(-5, -2, 8, 8), 1, 1);
            p.drawPolyline(QPolygonF{{-2, -3}, {-2, -5}, {6, -5}, {6, 3}, {4, 3}});
            break;
        case Control::Close:
            p.drawLine(-5, -5, 5, 5);
            p.drawLine(-5, 5, 5, -5);
            break;
        }
    }
};
QPixmap notebook() {
    QPixmap icon(40, 40);
    icon.setDevicePixelRatio(2);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#219879"));
    p.drawRoundedRect(QRectF(2, 2, 16, 17), 3, 3);
    p.setBrush(QColor("#fafbf0"));
    p.drawRect(QRectF(5, 5, 10, 11));
    p.setPen(QPen(QColor("#17584c"), 1, Qt::SolidLine, Qt::RoundCap));
    for (int x : {7, 10, 13})
        p.drawLine(x, 3, x, 6);
    for (int y : {9, 11, 13})
        p.drawLine(7, y, y == 13 ? 10 : 13, y);
    return icon;
}
} // namespace

// Separate edge widgets avoid intercepting pointer events in the editor or menus.
class ResizeHandle final : public QWidget {
    Qt::Edges edges;

  public:
    ResizeHandle(QWidget *frame, Qt::Edges sides, Qt::CursorShape cursor)
        : QWidget(frame), edges(sides) {
        setCursor(cursor);
        setAttribute(Qt::WA_NoSystemBackground);
    }
    void place() {
        constexpr int grip = 5;
        const int w = parentWidget()->width(), h = parentWidget()->height();
        const auto horizontal = edges & (Qt::LeftEdge | Qt::RightEdge);
        const auto vertical = edges & (Qt::TopEdge | Qt::BottomEdge);
        const int x = horizontal == Qt::LeftEdge ? 0 : horizontal ? w - grip : grip;
        const int y = vertical == Qt::TopEdge ? 0 : vertical ? h - grip : grip;
        setGeometry(x, y, horizontal ? grip : w - 2 * grip, vertical ? grip : h - 2 * grip);
        setVisible(!window()->isMaximized() && !window()->isFullScreen());
        raise();
    }
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton)
            window()->windowHandle()->startSystemResize(edges);
    }
};

TitleStrip::TitleStrip(QWidget *panel, QTabBar *tabs, QToolButton *add) : QWidget(panel) {
    setObjectName("titleStrip");
    setAttribute(Qt::WA_StyledBackground);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    auto *mark = new QLabel;
    mark->setPixmap(notebook());
    mark->setAlignment(Qt::AlignCenter);
    mark->setFixedWidth(48);
    mark->setAttribute(Qt::WA_TransparentForMouseEvents);
    row->addWidget(mark);
    row->addWidget(tabs, 0, Qt::AlignBottom);
    row->addWidget(add, 0, Qt::AlignBottom);
    row->addSpacing(28);
    row->addStretch();
    auto *minimize = new CaptionButton("minimize", Control::Minimize, tr("Minimize"));
    maximize = new CaptionButton("maximize", Control::Maximize, tr("Maximize"));
    auto *close = new CaptionButton("closeWindow", Control::Close, tr("Close window"));
    for (QToolButton *button : QList<QToolButton *>{minimize, maximize, close})
        row->addWidget(button, 0, Qt::AlignTop);
    connect(minimize, &QToolButton::clicked, window(), &QWidget::showMinimized);
    connect(maximize, &QToolButton::clicked, this, &TitleStrip::toggleMaximized);
    connect(close, &QToolButton::clicked, window(), &QWidget::close);

    using namespace Qt;
    for (auto side : {LeftEdge, RightEdge, TopEdge, BottomEdge})
        handles.append(new ResizeHandle(
            window(), side, side == TopEdge || side == BottomEdge ? SizeVerCursor : SizeHorCursor));
    for (auto side :
         {LeftEdge | TopEdge, RightEdge | BottomEdge, RightEdge | TopEdge, LeftEdge | BottomEdge}) {
        const bool descending = side.testFlag(TopEdge) == side.testFlag(LeftEdge);
        handles.append(
            new ResizeHandle(window(), side, descending ? SizeFDiagCursor : SizeBDiagCursor));
    }
    window()->installEventFilter(this);
}
void TitleStrip::syncFrame() {
    const auto label = window()->isMaximized() ? tr("Restore") : tr("Maximize");
    maximize->setAccessibleName(label);
    maximize->setToolTip(label);
    maximize->update();
    for (auto *handle : handles)
        handle->place();
}
bool TitleStrip::eventFilter(QObject *object, QEvent *event) {
    if (event->type() == QEvent::Resize || event->type() == QEvent::Show ||
        event->type() == QEvent::WindowStateChange)
        syncFrame();
    return QWidget::eventFilter(object, event);
}
void TitleStrip::toggleMaximized() {
    if (window()->isMaximized())
        window()->showNormal();
    else
        window()->showMaximized();
}
void TitleStrip::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton)
        window()->windowHandle()->startSystemMove();
}
void TitleStrip::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton)
        toggleMaximized();
}
