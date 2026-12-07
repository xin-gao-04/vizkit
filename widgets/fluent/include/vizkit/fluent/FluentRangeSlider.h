#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QSlider>
#include <functional>

namespace vizkit { namespace fluent {

class FluentControl;

class FluentRangeSlider : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int lowerValue READ lowerValue WRITE setLowerValue NOTIFY lowerValueChanged)
    Q_PROPERTY(int upperValue READ upperValue WRITE setUpperValue NOTIFY upperValueChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)

public:
    using LabelFormatter = std::function<QString(int)>;

    explicit FluentRangeSlider(QWidget* parent = nullptr);

    int minimum() const { return minimum_; }
    int maximum() const { return maximum_; }
    void setRange(int minimum, int maximum);
    int singleStep() const { return step_; }
    void setSingleStep(int step);

    int minimumGap() const { return minimumGap_; }
    void setMinimumGap(int gap);
    int lowerValue() const { return lower_; }
    int upperValue() const { return upper_; }

    int tickInterval() const { return tickInterval_; }
    void setTickInterval(int interval);
    QSlider::TickPosition tickPosition() const { return tickPosition_; }
    void setTickPosition(QSlider::TickPosition position);
    bool valueLabelsVisible() const { return labelsVisible_; }
    void setValueLabelsVisible(bool visible);
    void setLabelFormatter(LabelFormatter formatter);

    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void setLowerValue(int lower);
    void setUpperValue(int upper);
    void setValues(int lower, int upper);

signals:
    void lowerValueChanged(int lower);
    void upperValueChanged(int upper);
    void rangeChanged(int lower, int upper);
    void controlSizeChanged(FluentSize size);

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    enum class Drag { None, Lower, Upper, Range, Overlap };

    int handleDiameter() const;
    int labelHeight() const;
    QRectF handleRect(int value) const;
    qreal position(int value) const;
    qreal availableWidth() const;
    qreal trackY() const;
    qint64 deltaForPixels(qreal pixels) const;
    qint64 draggedValue(int initial, qreal pixels) const;
    void placeHandles();
    void applyValues(int lower, int upper);
    void moveHandle(bool upper, qint64 value);
    void paintTicks(QPainter& painter, const QRectF& track) const;
    void paintLabels(QPainter& painter, qreal lowerX, qreal upperX) const;

    QWidget* lowerHandle_;
    QWidget* upperHandle_;
    FluentControl* control_;
    FluentControl* lowerControl_;
    FluentControl* upperControl_;
    int minimum_ = 0;
    int maximum_ = 100;
    int lower_ = 0;
    int upper_ = 100;
    int notifiedLower_ = lower_;
    int notifiedUpper_ = upper_;
    quint64 valueRevision_ = 0;
    int step_ = 1;
    int minimumGap_ = 0;
    int tickInterval_ = 0;
    QSlider::TickPosition tickPosition_ = QSlider::NoTicks;
    bool labelsVisible_ = false;
    LabelFormatter formatter_;
    FluentSize size_ = FluentSize::Medium;
    Drag drag_ = Drag::None;
    qreal dragX_ = 0.0;
    int dragLower_ = 0;
    int dragUpper_ = 0;
};

}} // namespace vizkit::fluent
