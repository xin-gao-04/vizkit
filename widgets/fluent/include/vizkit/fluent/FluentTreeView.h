#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPersistentModelIndex>
#include <QTreeView>

namespace vizkit { namespace fluent {
class FluentAnimation;
class FluentControl;
namespace detail { class CollectionDelegate; }

class FluentTreeView : public QTreeView
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(Appearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(bool indentGuidesVisible READ indentGuidesVisible WRITE setIndentGuidesVisible
               NOTIFY indentGuidesVisibleChanged)
    Q_PROPERTY(bool checkBoxesVisible READ checkBoxesVisible WRITE setCheckBoxesVisible
               NOTIFY checkBoxesVisibleChanged)

public:
    enum class Appearance { Subtle, SubtleAlpha, Transparent };
    Q_ENUM(Appearance)

    explicit FluentTreeView(QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    Appearance appearance() const { return appearance_; }
    bool indentGuidesVisible() const { return guides_; }
    bool checkBoxesVisible() const { return checks_; }
    void setControlSize(FluentSize value);
    void setAppearance(Appearance value);
    void setIndentGuidesVisible(bool value);
    void setCheckBoxesVisible(bool value);

signals:
    void controlSizeChanged(FluentSize value);
    void appearanceChanged(Appearance value);
    void indentGuidesVisibleChanged(bool value);
    void checkBoxesVisibleChanged(bool value);

protected:
    void drawBranches(QPainter* painter, const QRect& bounds, const QModelIndex& index) const override;
    void drawRow(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void animateBranch(const QModelIndex& index, bool expanded);
    void syncBusyAnimation();
    FluentControl* control_;
    detail::CollectionDelegate* delegate_;
    FluentAnimation* branch_;
    FluentAnimation* busy_;
    QPersistentModelIndex animatedIndex_;
    FluentSize size_ = FluentSize::Medium;
    Appearance appearance_ = Appearance::Subtle;
    bool guides_ = true;
    bool checks_ = true;
    bool paintedLoading_ = false;
};

}} // namespace vizkit::fluent
