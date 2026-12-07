#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QListView>

namespace vizkit { namespace fluent {
class FluentControl;
class FluentEmptyState;
namespace detail { class CollectionDelegate; }

class FluentListView : public QListView
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(bool dividersVisible READ dividersVisible WRITE setDividersVisible NOTIFY dividersVisibleChanged)

public:
    explicit FluentListView(QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    bool dividersVisible() const { return dividers_; }
    FluentEmptyState* emptyState() const { return empty_; }
    void setControlSize(FluentSize value);
    void setDividersVisible(bool value);
    void setModel(QAbstractItemModel* model) override;

signals:
    void controlSizeChanged(FluentSize value);
    void dividersVisibleChanged(bool value);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    FluentControl* control_;
    detail::CollectionDelegate* delegate_;
    FluentEmptyState* empty_;
    FluentSize size_ = FluentSize::Medium;
    bool dividers_ = false;
};

}} // namespace vizkit::fluent
