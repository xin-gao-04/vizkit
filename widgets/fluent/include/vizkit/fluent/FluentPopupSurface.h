#pragma once

#include <QPoint>
#include <QPointer>
#include <QWidget>

class QPainter;

namespace vizkit { namespace fluent {

class FluentPopupSurface : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(bool passive READ isPassive CONSTANT)

public:
    enum class FocusMode { Interactive, Passive, KeepAnchorFocus };
    explicit FluentPopupSurface(QWidget* owner = nullptr, bool passive = false);
    FluentPopupSurface(QWidget* owner, FocusMode mode);
    bool isPassive() const { return passive_; }
    void openAt(const QPoint& globalPosition);
    void openBelow(QWidget* anchor, const QRect& anchorRect = QRect());
    static void paintSurface(QPainter& painter, const QRectF& bounds);

signals:
    void dismissed();

protected:
    void setAnchorArrowEnabled(bool enabled) { arrow_ = enabled; update(); }
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QPoint fitOnScreen(const QPoint& position, const QRect& globalAnchor) const;
    FocusMode mode_;
    bool passive_;
    bool arrow_ = false;
    QRect globalAnchor_;
    QPointer<QWidget> anchor_;
};

}} // namespace vizkit::fluent
