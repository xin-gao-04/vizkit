#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QWidget>

class QHBoxLayout;

namespace vizkit { namespace fluent {
class FluentButton;

class FluentPagination : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(int pageCount READ pageCount WRITE setPageCount NOTIFY pageCountChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)

public:
    explicit FluentPagination(QWidget* parent = nullptr);
    int page() const { return page_; }
    int pageCount() const { return count_; }
    FluentSize controlSize() const { return size_; }
    void setPage(int page);
    void setPageCount(int count);
    void setControlSize(FluentSize size);

signals:
    void pageChanged(int value);
    void pageCountChanged(int value);
    void controlSizeChanged(FluentSize value);

private:
    void rebuild();
    QHBoxLayout* pages_;
    FluentButton* previous_;
    FluentButton* next_;
    int page_ = 1;
    int count_ = 0;
    FluentSize size_ = FluentSize::Medium;
};

}} // namespace vizkit::fluent
