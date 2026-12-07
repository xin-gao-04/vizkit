#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPointer>
#include <QWidget>

class QHBoxLayout;
class QVBoxLayout;

namespace vizkit { namespace fluent {

class FluentLabel;

class FluentCard : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged)
    Q_PROPERTY(Elevation elevation READ elevation WRITE setElevation NOTIFY elevationChanged)
public:
    enum class Elevation { Flat, Low, Medium, High };
    Q_ENUM(Elevation)

    explicit FluentCard(QWidget* parent = nullptr);
    QString title() const;
    void setTitle(const QString& title);
    QString subtitle() const;
    void setSubtitle(const QString& subtitle);
    Elevation elevation() const { return elevation_; }
    void setElevation(Elevation elevation);
    QWidget* contentWidget() const { return content_; }
    void setContentWidget(QWidget* widget);
    void addActionWidget(QWidget* action);

signals:
    void titleChanged(const QString& title);
    void subtitleChanged(const QString& subtitle);
    void elevationChanged(Elevation elevation);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVBoxLayout* layout_;
    QHBoxLayout* actions_;
    QWidget* actionRow_;
    FluentLabel* title_;
    FluentLabel* subtitle_;
    QPointer<QWidget> content_;
    Elevation elevation_ = Elevation::Flat;
};

}} // namespace vizkit::fluent
