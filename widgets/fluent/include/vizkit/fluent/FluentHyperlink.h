#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QAbstractButton>
#include <QUrl>

namespace vizkit { namespace fluent {

class FluentControl;

class FluentHyperlink : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(QUrl url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(Appearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)

public:
    enum class Appearance { Inline, Standalone };
    Q_ENUM(Appearance)

    explicit FluentHyperlink(QWidget* parent = nullptr);
    explicit FluentHyperlink(const QString& text, QWidget* parent = nullptr);
    QUrl url() const { return url_; }
    void setUrl(const QUrl& url);
    Appearance appearance() const { return appearance_; }
    void setAppearance(Appearance appearance);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    QSize sizeHint() const override;

signals:
    void activated(const QUrl& url);
    void urlChanged(const QUrl& url);
    void appearanceChanged(Appearance appearance);
    void controlSizeChanged(FluentSize size);

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    FluentControl* control_;
    QUrl url_;
    Appearance appearance_ = Appearance::Inline;
    FluentSize size_ = FluentSize::Medium;
};

}} // namespace vizkit::fluent
