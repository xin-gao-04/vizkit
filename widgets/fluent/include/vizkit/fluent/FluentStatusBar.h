#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QTimer>
#include <QWidget>

class QHBoxLayout;
class QLabel;

namespace vizkit { namespace fluent {

class FluentLabel;
class FluentProgressBar;

class FluentStatusBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(ProgressMode progressMode READ progressMode WRITE setProgressMode NOTIFY progressModeChanged)

public:
    enum class ProgressMode { Hidden, Determinate, Indeterminate };
    Q_ENUM(ProgressMode)

    explicit FluentStatusBar(QWidget* parent = nullptr);

    // Items are reparented and appear in insertion order on each side.
    void addLeftItem(QWidget* item);
    void addRightItem(QWidget* item);
    FluentLabel* addLeftItem(const QString& text);
    FluentLabel* addRightItem(const QString& text);

    QString currentMessage() const;
    void showMessage(const QString& text, int timeoutMs = 0, FluentStatus status = FluentStatus::Neutral);
    void clearMessage();

    ProgressMode progressMode() const { return progressMode_; }
    void setProgressMode(ProgressMode mode);
    FluentProgressBar* progressBar() const { return progress_; }

signals:
    void messageChanged(const QString& text);
    void progressModeChanged(vizkit::fluent::FluentStatusBar::ProgressMode mode);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void applyTheme();

    QHBoxLayout* left_;
    QHBoxLayout* right_;
    QLabel* message_;
    FluentProgressBar* progress_;
    QTimer messageTimer_;
    FluentStatus messageStatus_ = FluentStatus::Neutral;
    ProgressMode progressMode_ = ProgressMode::Hidden;
};

}} // namespace vizkit::fluent
