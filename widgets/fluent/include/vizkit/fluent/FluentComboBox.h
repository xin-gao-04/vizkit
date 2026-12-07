#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPushButton>
#include <QElapsedTimer>
#include <QModelIndex>
#include <vector>

namespace vizkit { namespace fluent {
class FluentControl;
namespace detail { class PickerPopup; }

class FluentComboBox : public QPushButton
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString currentText READ currentText NOTIFY currentTextChanged)
    Q_PROPERTY(QModelIndexList selectedIndexes READ selectedIndexes WRITE setSelectedIndexes NOTIFY selectionChanged)
    Q_PROPERTY(QString placeholderText READ placeholderText WRITE setPlaceholderText NOTIFY placeholderTextChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(FluentFieldAppearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(FluentValidation validation READ validation WRITE setValidation NOTIFY validationChanged)
    Q_PROPERTY(bool multiSelect READ isMultiSelect WRITE setMultiSelect NOTIFY multiSelectChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)
    Q_PROPERTY(bool popupVisible READ isPopupVisible NOTIFY popupVisibleChanged)

public:
    explicit FluentComboBox(QWidget* parent = nullptr);
    QAbstractItemModel* model() const;
    int currentIndex() const;
    QString currentText() const;
    QModelIndexList selectedIndexes() const;
    QString placeholderText() const { return placeholder_; }
    FluentSize controlSize() const { return size_; }
    FluentFieldAppearance appearance() const { return appearance_; }
    FluentValidation validation() const { return validation_; }
    bool isMultiSelect() const;
    bool isLoading() const;
    bool isPopupVisible() const;
    void setModel(QAbstractItemModel* value);
    void setItems(const QStringList& items);
    void setCurrentIndex(int row);
    void setSelectedIndexes(const QModelIndexList& value);
    void setPlaceholderText(const QString& value);
    void setControlSize(FluentSize value);
    void setAppearance(FluentFieldAppearance value);
    void setValidation(FluentValidation value);
    void setMultiSelect(bool value);
    void setLoading(bool value);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void showPopup();
    void hidePopup();

signals:
    void modelChanged(QAbstractItemModel* model);
    void currentIndexChanged(int row);
    void currentTextChanged(const QString& text);
    void selectionChanged(const QModelIndexList& indexes);
    void placeholderTextChanged(const QString& value);
    void controlSizeChanged(FluentSize value);
    void appearanceChanged(FluentFieldAppearance value);
    void validationChanged(FluentValidation value);
    void multiSelectChanged(bool value);
    void loadingChanged(bool value);
    void popupVisibleChanged(bool visible);
    void activated(const QModelIndex& index);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    void syncSelection();
    FluentControl* control_;
    detail::PickerPopup* popup_;
    QString placeholder_;
    QString lastText_;
    std::vector<QPersistentModelIndex> lastSelection_;
    int lastRow_ = -1;
    QElapsedTimer typeAheadClock_;
    QString typeAhead_;
    FluentSize size_ = FluentSize::Medium;
    FluentFieldAppearance appearance_ = FluentFieldAppearance::Outline;
    FluentValidation validation_ = FluentValidation::None;
};

}} // namespace vizkit::fluent
