#pragma once

#include <vizkit/fluent/FluentTextInput.h>
#include <QModelIndex>
#include <QPair>
#include <QVector>
#include <vector>

namespace vizkit { namespace fluent {
namespace detail { class PickerPopup; class TagStrip; }

class FluentAutoComplete : public FluentTextInput
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QModelIndexList selectedIndexes READ selectedIndexes WRITE setSelectedIndexes NOTIFY selectionChanged)
    Q_PROPERTY(bool multiSelect READ isMultiSelect WRITE setMultiSelect NOTIFY multiSelectChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)
    Q_PROPERTY(bool popupVisible READ isPopupVisible NOTIFY popupVisibleChanged)

public:
    explicit FluentAutoComplete(QWidget* parent = nullptr);
    QAbstractItemModel* model() const;
    int currentIndex() const;
    QModelIndexList selectedIndexes() const;
    bool isMultiSelect() const;
    bool isLoading() const;
    bool isPopupVisible() const;
    void setModel(QAbstractItemModel* value);
    void setItems(const QStringList& items);
    void setCurrentIndex(int row);
    void setSelectedIndexes(const QModelIndexList& value);
    void setMultiSelect(bool value);
    void setLoading(bool value);

    // Case-insensitive, nonoverlapping UTF-16 (start, length) pairs.
    static QVector<QPair<int, int>> matchRanges(const QString& text, const QString& query);

public slots:
    void showPopup();
    void hidePopup();

signals:
    void modelChanged(QAbstractItemModel* model);
    void currentIndexChanged(int row);
    void selectionChanged(const QModelIndexList& indexes);
    void multiSelectChanged(bool value);
    void loadingChanged(bool value);
    void popupVisibleChanged(bool visible);
    void activated(const QModelIndex& index);

protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void syncSelection();
    void syncTags();
    detail::PickerPopup* popup_;
    QPointer<detail::TagStrip> tags_;
    FluentButton* expand_;
    std::vector<QPersistentModelIndex> lastSelection_;
    int lastRow_ = -1;
    bool editing_ = false;
};

}} // namespace vizkit::fluent
