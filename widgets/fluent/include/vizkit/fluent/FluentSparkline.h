#pragma once

#include <QVector>
#include <QWidget>

class QPainter;

namespace vizkit { namespace fluent {

class FluentSparkline : public QWidget
{
    Q_OBJECT

public:
    enum class Variant { Line, Area, Bar };
    Q_ENUM(Variant)

    struct Appearance {
        Variant variant = Variant::Line;
        int colorIndex = 0;
        bool showLast = true;
        bool showExtrema = false;
    };

    explicit FluentSparkline(QWidget* parent = nullptr);
    void setValues(QVector<double> values);
    const QVector<double>& values() const { return values_; }
    void setAppearance(Appearance appearance);
    Appearance appearance() const { return appearance_; }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    static void paint(QPainter& painter, const QRectF& bounds, const QVector<double>& values,
                      Appearance appearance);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVector<double> values_;
    Appearance appearance_;
};

}} // namespace vizkit::fluent
