#include <vizkit/fluent/FluentPropertyGrid.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentCheckBox.h>
#include <vizkit/fluent/FluentComboBox.h>
#include <vizkit/fluent/FluentDoubleSpinBox.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentScrollBar.h>
#include <vizkit/fluent/FluentSearchBox.h>
#include <vizkit/fluent/FluentSpinBox.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentUnitSpinBox.h>

#include <QApplication>
#include <QColorDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMetaClassInfo>
#include <QMetaProperty>
#include <QPainterPath>
#include <QPointer>
#include <QSet>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace vizkit { namespace fluent {
namespace {

using T = FluentTokens;
using S = FluentSpace;
using C = FluentColor;
using Draw = FluentStyleHelper;
using Descriptor = FluentPropertyDescriptor;
using Values = QVector<QVariant>;
using Change = std::function<QVariant(const QVariant&, int)>;
using Sync = std::function<void(const Values&)>;

constexpr auto small = FluentSize::Small;
constexpr int idRole = Qt::UserRole;
constexpr int hasEditorRole = Qt::UserRole + 1;
const T& tokens() { return FluentTheme::instance().tokens(); }
QColor color(C role) { return tokens().color(role); }
int space(S token) { return T::space(token); }

bool mixed(const Values& values)
{
    return std::any_of(values.cbegin(), values.cend(), [&](const QVariant& value) {
        return value != values.first();
    });
}

bool equalValues(const Values& a, const Values& b)
{
    return std::equal(a.cbegin(), a.cend(), b.cbegin(), b.cend(), [](const QVariant& left, const QVariant& right) {
        return left.userType() == right.userType() && left == right;
    });
}

QVariant editValue(const Values& values)
{
    if (!mixed(values))
        return values.value(0);
    return values.toList();
}

QString propertyName(const Descriptor& descriptor)
{
    return descriptor.displayName.isEmpty() ? descriptor.id : descriptor.displayName;
}

bool compatible(const Descriptor& a, const Descriptor& b)
{
    if (a.value.userType() != b.value.userType() || a.options.size() != b.options.size() ||
        a.unitCategory != b.unitCategory)
        return false;
    for (int i = 0; i < a.options.size(); ++i) {
        if (a.options[i].text != b.options[i].text ||
            a.options[i].value.userType() != b.options[i].value.userType() ||
            a.options[i].value != b.options[i].value)
            return false;
    }
    return true;
}

int componentCount(int type)
{
    switch (type) {
    case QMetaType::QPoint:
    case QMetaType::QPointF:
    case QMetaType::QSize:
    case QMetaType::QSizeF: return 2;
    case QMetaType::QRectF: return 4;
    default: return 0;
    }
}

QString componentName(int type, int part)
{
    static const QStringList labels{QStringLiteral("X"), QStringLiteral("Y"),
                                    QStringLiteral("W"), QStringLiteral("H")};
    return labels[part + (type == QMetaType::QSize || type == QMetaType::QSizeF ? 2 : 0)];
}

QVariant component(const QVariant& value, int part)
{
    if (part < 0)
        return value;
    switch (value.userType()) {
    case QMetaType::QPoint: return part == 0 ? value.toPoint().x() : value.toPoint().y();
    case QMetaType::QPointF: return part == 0 ? value.toPointF().x() : value.toPointF().y();
    case QMetaType::QSize: return part == 0 ? value.toSize().width() : value.toSize().height();
    case QMetaType::QSizeF: return part == 0 ? value.toSizeF().width() : value.toSizeF().height();
    case QMetaType::QRectF: {
        const auto rect = value.toRectF();
        const qreal parts[] = {rect.x(), rect.y(), rect.width(), rect.height()};
        return parts[part];
    }
    default: return value;
    }
}

template<class Number>
QPair<Number, Number> numericRange(const Descriptor& descriptor)
{
    const auto minimum = descriptor.minimum.isValid() ? descriptor.minimum.value<Number>() :
                                                         std::numeric_limits<Number>::lowest();
    const auto maximum = descriptor.maximum.isValid() ? descriptor.maximum.value<Number>() :
                                                         std::numeric_limits<Number>::max();
    return {minimum, qMax(minimum, maximum)};
}

template<class Number>
QPair<double, double> unitNumberLimits()
{
    return {double(std::numeric_limits<Number>::lowest()), double(std::numeric_limits<Number>::max())};
}

bool needsExactIntegerEditor(int type)
{
    return type == QMetaType::LongLong || type == QMetaType::ULongLong ||
           (std::numeric_limits<unsigned long>::digits > std::numeric_limits<double>::digits &&
            (type == QMetaType::Long || type == QMetaType::ULong));
}

QPair<double, double> unitNumberLimits(int type)
{
    switch (type) {
    case QMetaType::Double: return unitNumberLimits<double>();
    case QMetaType::Float: return unitNumberLimits<float>();
    case QMetaType::Int: return unitNumberLimits<int>();
    case QMetaType::UInt: return unitNumberLimits<uint>();
    case QMetaType::Long: return unitNumberLimits<long>();
    case QMetaType::ULong: return unitNumberLimits<ulong>();
    case QMetaType::Short: return unitNumberLimits<short>();
    case QMetaType::UShort: return unitNumberLimits<ushort>();
    case QMetaType::SChar: return unitNumberLimits<signed char>();
    case QMetaType::UChar: return unitNumberLimits<uchar>();
    case QMetaType::Char: return unitNumberLimits<char>();
    default: return {};
    }
}

template<class Number>
bool inExactRange(const Descriptor& descriptor, const QVariant& number)
{
    const auto range = numericRange<Number>(descriptor);
    const auto value = number.value<Number>();
    return value >= range.first && value <= range.second;
}

bool inRange(const Descriptor& descriptor, const QVariant& number)
{
    const auto type = number.userType();
    switch (type) {
    case QMetaType::LongLong: return inExactRange<qlonglong>(descriptor, number);
    case QMetaType::ULongLong: return inExactRange<qulonglong>(descriptor, number);
    case QMetaType::Long:
        if (needsExactIntegerEditor(type))
            return inExactRange<long>(descriptor, number);
        break;
    case QMetaType::ULong:
        if (needsExactIntegerEditor(type))
            return inExactRange<ulong>(descriptor, number);
        break;
    case QMetaType::Int:
        if (descriptor.unitCategory.isEmpty())
            return inExactRange<int>(descriptor, number);
        break;
    default: break;
    }
    if (unitNumberLimits(type).second > 0.0) {
        const auto range = numericRange<double>(descriptor);
        const auto value = number.toDouble();
        return std::isfinite(value) && value >= range.first && value <= range.second;
    }
    return true;
}

bool withinNumericLimits(const Descriptor& descriptor, const QVariant& before, const QVariant& after, int part)
{
    if (!descriptor.options.isEmpty())
        return true;
    const auto count = componentCount(after.userType());
    if (part >= 0 || count == 0)
        return inRange(descriptor, component(after, part));
    for (int axis = 0; axis < count; ++axis) {
        const auto number = component(after, axis);
        if (number != component(before, axis) && !inRange(descriptor, number))
            return false;
    }
    return true;
}

QVariant withComponent(const QVariant& value, int part, const QVariant& number)
{
    if (part < 0)
        return number;
    switch (value.userType()) {
    case QMetaType::QPoint: {
        auto point = value.toPoint();
        (part == 0 ? point.rx() : point.ry()) = number.toInt();
        return point;
    }
    case QMetaType::QPointF: {
        auto point = value.toPointF();
        (part == 0 ? point.rx() : point.ry()) = number.toDouble();
        return point;
    }
    case QMetaType::QSize: {
        auto size = value.toSize();
        (part == 0 ? size.rwidth() : size.rheight()) = number.toInt();
        return size;
    }
    case QMetaType::QSizeF: {
        auto size = value.toSizeF();
        (part == 0 ? size.rwidth() : size.rheight()) = number.toDouble();
        return size;
    }
    case QMetaType::QRectF: {
        auto rect = value.toRectF();
        const auto n = number.toDouble();
        switch (part) {
        case 0: rect.moveLeft(n); break;
        case 1: rect.moveTop(n); break;
        case 2: rect.setWidth(n); break;
        case 3: rect.setHeight(n); break;
        }
        return rect;
    }
    default: return number;
    }
}

QString colorText(const QColor& value)
{
    return value.isValid() ? value.name(value.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb) : QString();
}

class PropertyHeader final : public QHeaderView
{
public:
    explicit PropertyHeader(QWidget* parent) : QHeaderView(Qt::Horizontal, parent) {}

protected:
    QSize sectionSizeFromContents(int index) const override
    {
        auto result = QHeaderView::sectionSizeFromContents(index);
        result.setHeight(T::controlHeight(FluentSize::Medium));
        return result;
    }

    void paintSection(QPainter* painter, const QRect& rect, int index) const override
    {
        painter->save();
        painter->setClipRect(rect);
        painter->fillRect(rect, color(C::NeutralBackground2));
        painter->setPen(color(C::NeutralStroke2));
        painter->drawLine(rect.bottomLeft(), rect.bottomRight());
        painter->drawLine(rect.topRight(), rect.bottomRight());
        painter->setPen(color(C::NeutralForeground2));
        const auto font = T::font(FluentTextStyle::Body1Strong);
        painter->setFont(font);
        const int pad = space(S::M);
        const auto textRect = rect.adjusted(pad, 0, -pad, 0);
        const auto title = model()->headerData(index, Qt::Horizontal).toString();
        painter->drawText(textRect, Qt::AlignLeading | Qt::AlignVCenter,
                          Draw::elide(QFontMetrics(font), title, textRect.width()));
        painter->restore();
    }
};

class PropertyDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return QSize(0, T::controlHeight(small) + 2 * space(S::Xs));
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const bool category = !index.parent().isValid();
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        auto cell = option;
        initStyleOption(&cell, index);
        painter->save();
        painter->setClipRect(cell.rect);
        painter->fillRect(cell.rect, color(selected ? C::NeutralBackground1Selected :
                                          category ? C::NeutralBackground2 : C::NeutralBackground1));
        painter->setPen(color(C::NeutralStroke2));
        painter->drawLine(cell.rect.bottomLeft(), cell.rect.bottomRight());
        if (!category && index.column() == 0)
            painter->drawLine(cell.rect.topRight(), cell.rect.bottomRight());
        const auto font = T::font(category ? FluentTextStyle::Body1Strong : FluentTextStyle::Body1);
        painter->setFont(font);
        painter->setPen(color(cell.state.testFlag(QStyle::State_Enabled) ? C::NeutralForeground1 :
                                                                         C::NeutralForegroundDisabled));
        const int pad = space(S::S);
        const auto textRect = cell.rect.adjusted(pad, 0, -pad, 0);
        if (!index.data(hasEditorRole).toBool()) {
            painter->drawText(textRect, Qt::AlignLeading | Qt::AlignVCenter,
                              Draw::elide(QFontMetrics(font), cell.text, textRect.width()));
        }
        if (option.state.testFlag(QStyle::State_HasFocus))
            Draw::focusRing(*painter, cell.rect, T::radius(FluentRadius::Small), tokens());
        painter->restore();
    }
};

class PropertyTree final : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;

protected:
    void drawBranches(QPainter* painter, const QRect& rect, const QModelIndex& index) const override
    {
        const bool category = !index.parent().isValid();
        painter->fillRect(rect, color(category ? C::NeutralBackground2 : C::NeutralBackground1));
        const auto pen = painter->pen();
        painter->setPen(color(C::NeutralStroke2));
        painter->drawLine(rect.bottomLeft(), rect.bottomRight());
        painter->setPen(pen);
        if (category) {
            using Id = FluentIcons::Id;
            const int edge = T::iconSize(small);
            const auto arrow = isExpanded(index) ? Id::ChevronDown :
                layoutDirection() == Qt::RightToLeft ? Id::ChevronLeft : Id::ChevronRight;
            FluentIcons::paint(*painter, Draw::centered(rect, QSizeF(edge, edge)), arrow, color(C::NeutralForeground2));
        }
    }
};

template<class Box, class Number>
class PropertySpin final : public Box
{
public:
    explicit PropertySpin(QWidget* parent) : Box(parent)
    {
        this->setControlSize(small);
        this->setKeyboardTracking(false);
        QObject::connect(this->lineEdit(), &QLineEdit::textEdited, this, [this] {
            edited_ = this->hasAcceptableInput();
        });
    }

    void display(Number value, bool differs, const QString& placeholder)
    {
        if (initialized_ && baseline_ == value && differs_ == differs)
            return;
        initialized_ = true;
        resetDisplay(value, differs, placeholder);
    }

    void resetDisplay(Number value, bool differs, const QString& placeholder)
    {
        const QSignalBlocker block(this);
        const QSignalBlocker blockText(this->lineEdit());
        baseline_ = value;
        differs_ = differs;
        edited_ = false;
        this->setValue(value);
        this->lineEdit()->setPlaceholderText(differs ? placeholder : QString());
        this->lineEdit()->setText(textFromValue(this->value()));
    }

    bool takeEdit()
    {
        if (edited_) {
            edited_ = false;
            initialized_ = false;
            return true;
        }
        if (differs_)
            resetDisplay(baseline_, true, this->lineEdit()->placeholderText());
        return false;
    }

protected:
    QString textFromValue(Number value) const override
    {
        return differs_ && !edited_ ? QString() : Box::textFromValue(value);
    }

    void stepBy(int steps) override
    {
        const auto before = this->value();
        const bool alreadyEdited = edited_;
        edited_ = true;
        Box::stepBy(steps);
        edited_ = alreadyEdited || this->value() != before;
    }

    void wheelEvent(QWheelEvent* event) override
    {
        if (this->hasFocus())
            Box::wheelEvent(event);
        else
            event->ignore();
    }

private:
    Number baseline_ = 0;
    bool differs_ = false;
    bool edited_ = false;
    bool initialized_ = false;
};

class ColorSwatch final : public FluentButton
{
public:
    explicit ColorSwatch(QWidget* parent) : FluentButton(parent)
    {
        setControlSize(small);
        setFixedWidth(T::controlHeight(small) + space(S::S));
        setAccessibleName(FluentPropertyGrid::tr("Choose color"));
    }

    void setColor(const QColor& value) { value_ = value; update(); }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        FluentButton::paintEvent(event);
        QPainter painter(this);
        const int pad = space(S::Xs);
        const QRect sample = rect().adjusted(pad, pad, -pad, -pad);
        const auto radius = T::radius(FluentRadius::Small);
        if (value_.isValid() && value_.alpha() < 255) {
            QPainterPath clip;
            clip.addRoundedRect(sample, radius, radius);
            painter.save();
            painter.setClipPath(clip);
            painter.fillRect(sample, color(C::NeutralBackground1));
            const int tile = qMax(1, space(S::Xs));
            for (int y = 0; y < sample.height(); y += tile) {
                for (int x = (y / tile % 2) * tile; x < sample.width(); x += 2 * tile)
                    painter.fillRect(sample.x() + x, sample.y() + y, tile, tile, color(C::NeutralStroke2));
            }
            painter.restore();
        }
        Draw::roundedRect(painter, sample, radius, value_.isValid() ? value_ : color(C::NeutralBackgroundDisabled),
                          color(C::NeutralStroke2));
    }

private:
    QColor value_;
};

} // namespace

struct FluentPropertyGrid::Impl
{
    struct Row {
        Descriptor descriptor;
        Values values;
        QTreeWidgetItem* item;
    };
    struct Editor {
        QWidget* widget = nullptr;
        QVector<Sync> sync;
    };

    explicit Impl(FluentPropertyGrid* owner)
        : q(owner), search(new FluentSearchBox(owner)), tree(new PropertyTree(owner)) {}

    void rebuild(const QVector<QVector<Descriptor>>& sets);
    void rebuildObjects();
    void clearObjects();
    void refreshObjects(const QSet<QString>& changed = {}, bool all = true);
    void filter();
    void scheduleEditors();
    void updateEditors();
    void createEditor(const QString& id, const Row& row);
    void updateRow(const QString& id, const Row& row);
    bool apply(QString id, const Change& change, bool userEdit, int part = -1);

    template<class Box, class Number>
    void addSpin(Editor& editor, QHBoxLayout* layout, const QString& id, const Descriptor& descriptor, int part);
    void addText(Editor& editor, QHBoxLayout* layout, const QString& id, bool colorEditor);
    void addUnitSpin(Editor& editor, QHBoxLayout* layout, const QString& id, const Descriptor& descriptor);
    void commit(QWidget* editor, const QString& id, const QVariant& value, int part = -1);

    FluentPropertyGrid* q;
    FluentSearchBox* search;
    PropertyTree* tree;
    QHash<QString, Row> rows;
    QStringList ids;
    QHash<QString, QTreeWidgetItem*> categories;
    QSet<QString> collapsed;
    QHash<QString, Editor> editors;
    QList<QPointer<QObject>> objects;
    QVector<QMetaObject::Connection> connections;
    QHash<QObject*, QHash<int, QSet<QString>>> notifications;
    QSet<QString> pendingProperties;
    QSet<QString> variantProperties;
    bool includeObjectName = false;
    bool editorUpdatePending = false;
    bool writingObjects = false;
    bool refreshPending = false;
    unsigned revision = 0;
};

FluentPropertyGrid::FluentPropertyGrid(QWidget* parent)
    : QWidget(parent), d(new Impl(this))
{
    setAccessibleName(tr("Property grid"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(space(S::S));
    layout->addWidget(d->search);
    layout->addWidget(d->tree, 1);
    d->search->setAccessibleName(tr("Search properties"));
    setSearchPlaceholderText(tr("Search properties"));
    auto* tree = d->tree;
    tree->setAccessibleName(tr("Properties"));
    tree->setColumnCount(2);
    setColumnTitles(tr("Property"), tr("Value"));
    auto* header = new PropertyHeader(tree);
    tree->setHeader(header);
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(true);
    header->setMinimumSectionSize(T::minimumFieldWidth());
    header->resizeSection(0, 2 * T::minimumFieldWidth() + space(S::M));
    tree->setIndentation(T::iconSize(small) + space(S::Xs));
    tree->setUniformRowHeights(true);
    tree->setAllColumnsShowFocus(true);
    tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    tree->setFrameShape(QFrame::NoFrame);
    tree->setItemDelegate(new PropertyDelegate(tree));
    FluentScrollBar::installOn(tree);
    tree->viewport()->installEventFilter(this);

    connect(d->search, &QLineEdit::textChanged, this, [this](const QString& text) {
        d->filter();
        emit filterTextChanged(text);
    });
    connect(tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* item) {
        d->collapsed.remove(item->data(0, idRole).toString());
        d->scheduleEditors();
    });
    connect(tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* item) {
        d->collapsed.insert(item->data(0, idRole).toString());
        d->scheduleEditors();
    });
    const auto applyTheme = [this] {
        setPalette(tokens().widgetPalette());
        d->tree->viewport()->update();
        d->tree->header()->viewport()->update();
    };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
}

FluentPropertyGrid::~FluentPropertyGrid()
{
    d->clearObjects();
    d->editors.clear();
    d->tree->viewport()->removeEventFilter(this);
    delete d->tree;
}

bool FluentPropertyGrid::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == d->tree->viewport() && (event->type() == QEvent::Paint || event->type() == QEvent::Show))
        d->scheduleEditors();
    return QWidget::eventFilter(watched, event);
}

void FluentPropertyGrid::setProperties(const QVector<Descriptor>& properties) { setPropertySets({properties}); }

void FluentPropertyGrid::setPropertySets(const QVector<QVector<Descriptor>>& sets)
{
    d->clearObjects();
    d->rebuild(sets);
}

QStringList FluentPropertyGrid::propertyIds() const { return d->ids; }

QVariant FluentPropertyGrid::value(const QString& id) const
{
    const auto row = d->rows.constFind(id);
    return row == d->rows.cend() || mixed(row->values) ? QVariant() : row->values.first();
}

bool FluentPropertyGrid::isMixed(const QString& id) const
{
    const auto row = d->rows.constFind(id);
    return row != d->rows.cend() && mixed(row->values);
}

QVariantList FluentPropertyGrid::values(const QString& id) const
{
    const auto row = d->rows.constFind(id);
    return row == d->rows.cend() ? QVariantList() : row->values.toList();
}

bool FluentPropertyGrid::setValue(const QString& id, const QVariant& value)
{
    return d->apply(id, [&](const QVariant&, int) { return value; }, false);
}

bool FluentPropertyGrid::setValues(const QString& id, const QVariantList& values)
{
    const auto row = d->rows.constFind(id);
    if (row == d->rows.cend() || row->values.size() != values.size())
        return false;
    return d->apply(id, [&](const QVariant&, int index) { return values.at(index); }, false);
}

QString FluentPropertyGrid::filterText() const { return d->search->text(); }
void FluentPropertyGrid::setFilterText(const QString& text) { d->search->setText(text); }
void FluentPropertyGrid::setSearchPlaceholderText(const QString& text) { d->search->setPlaceholderText(text); }

void FluentPropertyGrid::setColumnTitles(const QString& name, const QString& value)
{
    d->tree->setHeaderLabels({name, value});
}

bool FluentPropertyGrid::isCategoryExpanded(const QString& category) const
{
    const auto* item = d->categories.value(category);
    return item && item->isExpanded();
}

void FluentPropertyGrid::setCategoryExpanded(const QString& category, bool expanded)
{
    if (auto* item = d->categories.value(category))
        item->setExpanded(expanded);
}

void FluentPropertyGrid::Impl::rebuild(const QVector<QVector<Descriptor>>& sets)
{
    ++revision;
    editors.clear();
    tree->clear();
    rows.clear();
    ids.clear();
    categories.clear();
    if (sets.isEmpty())
        return;

    QVector<QHash<QString, const Descriptor*>> byId;
    for (int i = 1; i < sets.size(); ++i) {
        QHash<QString, const Descriptor*> lookup;
        for (const auto& descriptor : sets[i])
            lookup.insert(descriptor.id, &descriptor);
        byId.append(lookup);
    }
    for (auto descriptor : sets.first()) {
        if (descriptor.id.isEmpty() || rows.contains(descriptor.id))
            continue;
        Values values{descriptor.value};
        for (const auto& lookup : qAsConst(byId)) {
            const auto* peer = lookup.value(descriptor.id);
            if (!peer || !compatible(descriptor, *peer))
                break;
            values.append(peer->value);
            descriptor.readOnly = descriptor.readOnly || peer->readOnly;
        }
        if (values.size() != sets.size())
            continue;
        auto*& category = categories[descriptor.category];
        if (!category) {
            const auto label = descriptor.category.isEmpty() ? q->tr("General") : descriptor.category;
            category = new QTreeWidgetItem(tree, {label});
            category->setFirstColumnSpanned(true);
            category->setData(0, idRole, descriptor.category);
        }
        auto* item = new QTreeWidgetItem(category, {propertyName(descriptor)});
        item->setData(0, idRole, descriptor.id);
        item->setToolTip(0, descriptor.description);
        item->setToolTip(1, descriptor.description);
        ids.append(descriptor.id);
        const auto row = rows.insert(descriptor.id, {descriptor, values, item});
        updateRow(row.key(), row.value());
    }
    for (auto category = categories.cbegin(); category != categories.cend(); ++category)
        category.value()->setExpanded(!collapsed.contains(category.key()));
    filter();
}

void FluentPropertyGrid::Impl::filter()
{
    const auto query = search->text().trimmed();
    for (auto group = categories.cbegin(); group != categories.cend(); ++group) {
        auto* category = group.value();
        const bool categoryMatches = category->text(0).contains(query, Qt::CaseInsensitive);
        bool any = false;
        for (int i = 0; i < category->childCount(); ++i) {
            auto* item = category->child(i);
            const bool matches = categoryMatches || item->text(0).contains(query, Qt::CaseInsensitive);
            item->setHidden(!matches);
            any = any || matches;
        }
        category->setHidden(!any);
        const QSignalBlocker block(tree);
        category->setExpanded(!query.isEmpty() || !collapsed.contains(group.key()));
    }
    scheduleEditors();
}

void FluentPropertyGrid::Impl::scheduleEditors()
{
    if (editorUpdatePending)
        return;
    editorUpdatePending = true;
    QTimer::singleShot(0, q, [this] {
        editorUpdatePending = false;
        if (tree->isVisible())
            updateEditors();
    });
}

void FluentPropertyGrid::Impl::updateEditors()
{
    QSet<QString> visible;
    const int bottom = tree->viewport()->height();
    for (auto* item = tree->itemAt(QPoint(0, 0)); item && tree->visualItemRect(item).top() < bottom;
         item = tree->itemBelow(item)) {
        if (!item->parent())
            continue;
        const auto id = item->data(0, idRole).toString();
        visible.insert(id);
        if (!editors.contains(id))
            createEditor(id, rows[id]);
    }
    const auto* focus = QApplication::focusWidget();
    for (auto it = editors.begin(); it != editors.end();) {
        const auto* widget = it->widget;
        if (visible.contains(it.key()) || (widget->isVisible() && focus && widget->isAncestorOf(focus))) {
            ++it;
            continue;
        }
        auto* item = rows[it.key()].item;
        it = editors.erase(it);
        tree->removeItemWidget(item, 1);
        item->setData(1, hasEditorRole, QVariant());
    }
}

void FluentPropertyGrid::Impl::updateRow(const QString& id, const Row& row)
{
    const auto& value = row.values.first();
    QString text = value.toString();
    if (mixed(row.values)) {
        text = q->tr("Mixed");
    } else if (!row.descriptor.options.isEmpty()) {
        for (const auto& option : row.descriptor.options) {
            if (value == option.value) {
                text = option.text;
                break;
            }
        }
    } else if (const int count = componentCount(value.userType())) {
        QStringList parts;
        for (int part = 0; part < count; ++part)
            parts.append(component(value, part).toString());
        text = parts.join(QStringLiteral(", "));
    } else if (value.userType() == QMetaType::QColor) {
        text = colorText(value.value<QColor>());
    }
    row.item->setText(1, text);
    const auto editor = editors.constFind(id);
    if (editor != editors.cend()) {
        for (const auto& sync : editor->sync)
            sync(row.values);
    }
}

template<class Box, class Number>
void FluentPropertyGrid::Impl::addSpin(Editor& editor, QHBoxLayout* layout, const QString& id,
                                       const Descriptor& descriptor, int part)
{
    auto* spin = new PropertySpin<Box, Number>(editor.widget);
    if (auto* decimal = qobject_cast<FluentDoubleSpinBox*>(spin))
        decimal->setDecimals(qBound(0, descriptor.decimals, 15));
    const auto range = numericRange<Number>(descriptor);
    spin->setRange(range.first, range.second);
    const auto step = descriptor.step.value<Number>();
    if (step > 0)
        spin->setSingleStep(step);
    auto name = propertyName(descriptor);
    if (part >= 0) {
        const auto label = componentName(descriptor.value.userType(), part);
        name += QLatin1Char(' ') + label;
        auto* caption = new QLabel(label, editor.widget);
        caption->setFont(T::font(FluentTextStyle::Caption1));
        caption->setBuddy(spin);
        layout->addWidget(caption);
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    }
    spin->setAccessibleName(name);
    spin->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    layout->addWidget(spin, 1);
    const auto placeholder = q->tr("Mixed");
    editor.sync.append([spin, part, placeholder](const Values& values) {
        const auto first = component(values.first(), part);
        const bool differs = std::any_of(values.cbegin() + 1, values.cend(), [&](const QVariant& value) {
            return component(value, part) != first;
        });
        spin->display(first.value<Number>(), differs, placeholder);
    });
    connect(spin, &QAbstractSpinBox::editingFinished, editor.widget, [this, spin, id, part] {
        if (spin->takeEdit())
            commit(spin->parentWidget(), id, spin->value(), part);
    });
}

void FluentPropertyGrid::Impl::addUnitSpin(Editor& editor, QHBoxLayout* layout, const QString& id,
                                          const Descriptor& descriptor)
{
    auto* spin = new FluentUnitSpinBox(editor.widget);
    spin->setControlSize(small);
    spin->setAccessibleName(propertyName(descriptor));
    spin->setUnitCategory(descriptor.unitCategory);
    if (!descriptor.unit.isEmpty())
        spin->setDisplayUnit(descriptor.unit);
    spin->setDecimals(descriptor.decimals);
    const auto range = numericRange<double>(descriptor);
    const auto typeLimits = unitNumberLimits(descriptor.value.userType());
    spin->setRange(qBound(typeLimits.first, range.first, typeLimits.second),
                   qBound(typeLimits.first, range.second, typeLimits.second));
    spin->setSingleStep(descriptor.step.toDouble());
    spin->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    layout->addWidget(spin, 1);

    const auto placeholder = q->tr("Mixed");
    const auto edited = std::make_shared<bool>(false);
    const auto markEdited = [edited] { *edited = true; };
    connect(spin, &QLineEdit::textEdited, editor.widget, markEdited);
    connect(spin, &FluentUnitSpinBox::valueChanged, editor.widget, markEdited);
    editor.sync.append([spin, placeholder, edited, baseline = 0.0, wasMixed = false](const Values& values) mutable {
        const auto first = values.first().toDouble();
        const bool differs = mixed(values);
        if (spin->isModified() && first == baseline && differs == wasMixed)
            return;
        baseline = first;
        wasMixed = differs;
        *edited = false;
        const QSignalBlocker block(spin);
        spin->setValue(first);
        spin->setPlaceholderText(differs ? placeholder : QString());
        if (differs)
            spin->setText(QString());
    });
    connect(spin, &QLineEdit::editingFinished, editor.widget, [this, spin, id, edited] {
        if (!*edited)
            return;
        *edited = false;
        const auto row = rows.constFind(id);
        if (row == rows.cend() || spin->text().isEmpty())
            return;
        const bool differs = mixed(row->values);
        if (spin->validation() == FluentValidation::Error) {
            if (differs)
                spin->setText(QString());
            return;
        }
        if (differs || spin->value() != row->values.first().toDouble())
            commit(spin->parentWidget(), id, spin->value());
    });
}

void FluentPropertyGrid::Impl::addText(Editor& editor, QHBoxLayout* layout, const QString& id, bool colorEditor)
{
    auto* text = new FluentTextInput(editor.widget);
    text->setControlSize(small);
    text->setAccessibleName(propertyName(rows[id].descriptor));
    layout->addWidget(text, 1);
    const auto placeholder = q->tr("Mixed");
    editor.sync.append([text, colorEditor, placeholder](const Values& values) {
        const bool differs = mixed(values);
        const auto& value = values.first();
        text->setPlaceholderText(differs ? placeholder : QString());
        text->setText(differs ? QString() : colorEditor ? colorText(value.value<QColor>()) : value.toString());
        text->setModified(false);
    });
    connect(text, &QLineEdit::editingFinished, editor.widget, [this, text, id, colorEditor] {
        if (!text->isModified())
            return;
        text->setModified(false);
        if (!colorEditor) {
            commit(text->parentWidget(), id, text->text());
            return;
        }
        const auto hex = text->text().trimmed();
        const QColor chosen(hex);
        if (hex.startsWith(QLatin1Char('#')) && (hex.size() == 7 || hex.size() == 9) && chosen.isValid())
            commit(text->parentWidget(), id, chosen);
        else if (editors.value(id).widget == text->parentWidget())
            updateRow(id, rows[id]);
    });
}

void FluentPropertyGrid::Impl::createEditor(const QString& id, const Row& row)
{
    const auto& descriptor = row.descriptor;
    const auto type = descriptor.value.userType();
    const auto name = propertyName(descriptor);
    const auto units = descriptor.unitCategory.isEmpty() ? FluentUnitCategory{} :
                       FluentUnitTable::category(descriptor.unitCategory);
    Editor editor{new QWidget(tree->viewport()), {}};
    editor.widget->setObjectName(QStringLiteral("fluent-property-") + id);
    editor.widget->setToolTip(descriptor.description);
    auto* layout = new QHBoxLayout(editor.widget);
    const int pad = space(S::Xs);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->setSpacing(pad);
    auto* container = editor.widget;
    const auto placeholder = q->tr("Mixed");
    if (!descriptor.options.isEmpty()) {
        auto* combo = new FluentComboBox(container);
        combo->setControlSize(small);
        combo->setAccessibleName(name);
        QStringList names;
        for (const auto& option : descriptor.options)
            names.append(option.text);
        combo->setItems(names);
        layout->addWidget(combo);
        const auto options = descriptor.options;
        editor.sync.append([combo, options, placeholder](const Values& values) {
            const auto match = std::find_if(options.cbegin(), options.cend(), [&](const FluentPropertyOption& option) {
                return option.value == values.first();
            });
            const bool differs = mixed(values);
            combo->setPlaceholderText(differs ? placeholder : values.first().toString());
            combo->setCurrentIndex(differs || match == options.cend() ? -1 : int(match - options.cbegin()));
        });
        connect(combo, &FluentComboBox::activated, container, [this, container, id, options](const QModelIndex& index) {
            if (index.isValid() && index.row() < options.size())
                commit(container, id, options[index.row()].value);
        });
    } else if (!units.name.isEmpty() && needsExactIntegerEditor(type)) {
        addText(editor, layout, id, false);
        auto* unit = new QLabel(units.baseUnit, container);
        unit->setTextFormat(Qt::PlainText);
        layout->addWidget(unit);
    } else if (!units.name.isEmpty() && unitNumberLimits(type).second > 0.0) {
        addUnitSpin(editor, layout, id, descriptor);
    } else if (type == QMetaType::Bool) {
        auto* check = new FluentCheckBox(container);
        check->setControlSize(small);
        check->setAccessibleName(name);
        layout->addWidget(check, 0, Qt::AlignLeading);
        editor.sync.append([check](const Values& values) {
            const bool differs = mixed(values);
            check->setTristate(differs);
            check->setCheckState(differs ? Qt::PartiallyChecked : values.first().toBool() ? Qt::Checked : Qt::Unchecked);
        });
        connect(check, &QCheckBox::clicked, container, [this, container, id](bool checked) {
            commit(container, id, checked);
        });
    } else if (type == QMetaType::QColor) {
        auto* swatch = new ColorSwatch(container);
        layout->addWidget(swatch);
        addText(editor, layout, id, true);
        editor.sync.append([swatch](const Values& values) {
            swatch->setColor(mixed(values) ? QColor() : values.first().value<QColor>());
        });
        connect(swatch, &QPushButton::clicked, container, [this, container, id] {
            if (editors.value(id).widget != container)
                return;
            auto* dialog = new QColorDialog(rows[id].values.first().value<QColor>(), container);
            dialog->setOption(QColorDialog::ShowAlphaChannel);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &QColorDialog::colorSelected, container, [this, container, id](const QColor& chosen) {
                commit(container, id, chosen);
            });
            dialog->open();
        });
    } else if (const int parts = componentCount(type)) {
        for (int part = 0; part < parts; ++part) {
            if (type == QMetaType::QPoint || type == QMetaType::QSize)
                addSpin<FluentSpinBox, int>(editor, layout, id, descriptor, part);
            else
                addSpin<FluentDoubleSpinBox, double>(editor, layout, id, descriptor, part);
        }
    } else if (type == QMetaType::Int) {
        addSpin<FluentSpinBox, int>(editor, layout, id, descriptor, -1);
    } else if (type == QMetaType::Double || type == QMetaType::Float) {
        addSpin<FluentDoubleSpinBox, double>(editor, layout, id, descriptor, -1);
    } else {
        addText(editor, layout, id, false);
        if (type != QMetaType::QString)
            container->setDisabled(true);
    }
    if (descriptor.readOnly)
        container->setDisabled(true);
    const auto inserted = editors.insert(id, editor);
    for (const auto& sync : inserted->sync)
        sync(row.values);
    tree->setItemWidget(row.item, 1, container);
    row.item->setData(1, hasEditorRole, true);
}

void FluentPropertyGrid::Impl::commit(QWidget* editor, const QString& id, const QVariant& value, int part)
{
    if (editors.value(id).widget != editor || !editor->isEnabled())
        return;
    const QPointer<FluentPropertyGrid> owner(q);
    const auto property = id;
    if (!apply(property, [&](const QVariant& current, int) { return withComponent(current, part, value); }, true, part) &&
        owner && editors.value(property).widget == editor) {
        updateRow(property, rows[property]);
    }
}

bool FluentPropertyGrid::Impl::apply(QString id, const Change& change, bool userEdit, int part)
{
    auto row = rows.find(id);
    if (row == rows.end() || writingObjects || (row->descriptor.readOnly && (userEdit || !objects.isEmpty())))
        return false;
    const auto old = row->values;
    const auto name = id.toLatin1();
    const auto targets = objects;
    if (!targets.isEmpty() && targets.size() != old.size())
        return false;
    Values updated;
    for (int i = 0; i < old.size(); ++i) {
        if (!targets.isEmpty() && !targets[i])
            return false;
        const auto& value = old[i];
        auto next = change(value, i);
        const auto* meta = targets.isEmpty() ? nullptr : targets[i]->metaObject();
        const bool variant = meta && meta->property(meta->indexOfProperty(name.constData())).userType() == QMetaType::QVariant;
        const auto type = value.userType();
        if (!variant && next.userType() != type) {
            const auto limits = unitNumberLimits(type);
            if (limits.second > 0.0 && type != QMetaType::Double && type != QMetaType::Float &&
                !needsExactIntegerEditor(type)) {
                bool numeric = false;
                const auto rounded = std::round(next.toDouble(&numeric));
                if (numeric && !(rounded >= limits.first && rounded <= limits.second))
                    return false;
            }
            if (!next.convert(type))
                return false;
        }
        if (!withinNumericLimits(row->descriptor, value, next, part))
            return false;
        updated.append(next);
    }

    bool ok = true;
    const auto version = revision;
    auto before = old;
    if (!targets.isEmpty()) {
        const QPointer<FluentPropertyGrid> owner(q);
        writingObjects = true;
        for (int i = 0; i < targets.size(); ++i) {
            if (!targets[i]) {
                ok = false;
                continue;
            }
            if (updated[i].userType() == old[i].userType() && updated[i] == old[i])
                continue;
            const bool written = targets[i]->setProperty(name.constData(), updated[i]);
            if (!owner)
                return false;
            if (revision != version) {
                writingObjects = false;
                return false;
            }
            ok = written && ok;
        }
        const bool enumerated = !row->descriptor.options.isEmpty();
        before.clear();
        updated.clear();
        for (int i = 0; i < targets.size(); ++i) {
            if (!targets[i]) {
                ok = false;
                continue;
            }
            auto current = targets[i]->property(name.constData());
            if (!owner)
                return false;
            if (revision != version) {
                writingObjects = false;
                return false;
            }
            if (!targets[i]) {
                ok = false;
                continue;
            }
            before.append(old[i]);
            updated.append(enumerated ? QVariant(current.toInt()) : current);
        }
        auto changed = pendingProperties;
        pendingProperties.clear();
        const bool refreshAll = refreshPending;
        refreshPending = false;
        writingObjects = false;
        if (updated.size() != targets.size()) {
            // A setter can process the original destruction notification before the edit returns.
            QTimer::singleShot(0, q, &FluentPropertyGrid::refresh);
        } else {
            const auto type = row->descriptor.value.userType();
            if (std::any_of(updated.cbegin(), updated.cend(), [type](const QVariant& value) {
                    return value.userType() != type;
                })) {
                rebuildObjects();
            } else {
                row->values = updated;
                updateRow(id, row.value());
                changed.remove(id);
                refreshObjects(changed, refreshAll);
            }
        }
        if (!owner)
            return false;
    } else {
        row->values = updated;
        updateRow(id, row.value());
    }
    if (userEdit && !equalValues(updated, before))
        emit q->propertyEdited(id, editValue(before), editValue(updated));
    return ok;
}

void FluentPropertyGrid::setObjects(const QList<QObject*>& objects, bool includeObjectName)
{
    d->clearObjects();
    d->includeObjectName = includeObjectName;
    const auto slot = metaObject()->method(metaObject()->indexOfSlot("objectPropertyChanged()"));
    for (auto* object : objects) {
        if (!object || object->thread() != thread() || d->objects.contains(object))
            continue;
        d->objects.append(object);
        d->connections.append(connect(object, &QObject::destroyed, this, [this](QObject* destroyed) {
            d->notifications.remove(destroyed);
            QTimer::singleShot(0, this, &FluentPropertyGrid::refresh);
        }));
        const auto* meta = object->metaObject();
        auto& notifications = d->notifications[object];
        for (int i = 0; i < meta->propertyCount(); ++i) {
            const auto property = meta->property(i);
            const auto id = QString::fromLatin1(property.name());
            if (property.isReadable() && property.hasNotifySignal() &&
                (includeObjectName || id != QLatin1String("objectName")))
                notifications[property.notifySignalIndex()].insert(id);
        }
        for (const int index : notifications.keys())
            d->connections.append(connect(object, meta->method(index), this, slot));
    }
    d->rebuildObjects();
}

void FluentPropertyGrid::objectPropertyChanged()
{
    const auto source = d->notifications.constFind(sender());
    if (source == d->notifications.cend())
        return;
    const auto properties = source->value(senderSignalIndex());
    if (properties.isEmpty())
        return;
    if (d->writingObjects)
        d->pendingProperties.unite(properties);
    else
        d->refreshObjects(properties, false);
}

void FluentPropertyGrid::Impl::clearObjects()
{
    for (const auto& connection : qAsConst(connections))
        QObject::disconnect(connection);
    connections.clear();
    objects.clear();
    notifications.clear();
    pendingProperties.clear();
    variantProperties.clear();
    refreshPending = false;
}

void FluentPropertyGrid::Impl::rebuildObjects()
{
    const QPointer<FluentPropertyGrid> owner(q);
    const auto version = revision;
    const auto targets = objects;
    QSet<QString> variants;
    QVector<QVector<Descriptor>> sets;
    for (const auto& object : targets) {
        if (!object)
            continue;
        QVector<Descriptor> properties;
        const auto* meta = object->metaObject();
        for (int i = 0; i < meta->propertyCount(); ++i) {
            const auto property = meta->property(i);
            if (!property.isReadable())
                continue;
            Descriptor descriptor;
            descriptor.id = QString::fromLatin1(property.name());
            if (!includeObjectName && descriptor.id == QLatin1String("objectName"))
                continue;
            if (property.userType() == QMetaType::QVariant)
                variants.insert(descriptor.id);
            descriptor.readOnly = !property.isWritable() || property.isFlagType();
            descriptor.value = property.read(object);
            if (!owner || revision != version || !object)
                return;
            const auto hint = QByteArray("unit:") + property.name();
            const int unitInfo = meta->indexOfClassInfo(hint.constData());
            if (unitInfo >= 0) {
                const auto units = QString::fromUtf8(meta->classInfo(unitInfo).value());
                descriptor.unitCategory = units.section(QLatin1Char(':'), 0, 0).trimmed();
                descriptor.unit = units.section(QLatin1Char(':'), 1).trimmed();
            }
            if (property.isEnumType() && !property.isFlagType()) {
                descriptor.value = descriptor.value.toInt();
                const auto enumerator = property.enumerator();
                for (int key = 0; key < enumerator.keyCount(); ++key) {
                    descriptor.options.append({QString::fromLatin1(enumerator.key(key)), enumerator.value(key)});
                }
            }
            properties.append(descriptor);
        }
        sets.append(properties);
    }
    variantProperties = variants;
    rebuild(sets);
}

void FluentPropertyGrid::Impl::refreshObjects(const QSet<QString>& changed, bool all)
{
    if (objects.isEmpty() || (!all && changed.isEmpty()))
        return;
    if (writingObjects) {
        refreshPending = refreshPending || all;
        return;
    }
    const int before = objects.size();
    objects.removeAll(QPointer<QObject>());
    if (objects.size() != before) {
        rebuildObjects();
        return;
    }
    const auto properties = all ? ids : changed.values();
    const auto targets = objects;
    const auto version = revision;
    const QPointer<FluentPropertyGrid> owner(q);
    for (const auto& id : properties) {
        auto row = rows.find(id);
        if (row == rows.end()) {
            if (variantProperties.contains(id)) {
                rebuildObjects();
                return;
            }
            continue;
        }
        const auto name = id.toLatin1();
        const bool enumerated = !row->descriptor.options.isEmpty();
        const int type = row->descriptor.value.userType();
        Values values;
        for (const auto& object : targets) {
            if (!object)
                return;
            auto value = object->property(name.constData());
            if (!owner || revision != version)
                return;
            if (enumerated)
                value = value.toInt();
            if (value.userType() != type) {
                rebuildObjects();
                return;
            }
            values.append(value);
        }
        if (!equalValues(values, row->values)) {
            row->values = values;
            updateRow(id, row.value());
        }
    }
    if (all) {
        for (const auto& id : qAsConst(variantProperties)) {
            if (!rows.contains(id)) {
                rebuildObjects();
                return;
            }
        }
    }
}

void FluentPropertyGrid::refresh() { d->refreshObjects(); }

}} // namespace vizkit::fluent
