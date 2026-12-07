#include "GalleryWindow.h"
#include "GalleryChinese.h"

#include <vizkit/fluent/Fluent.h>

#include <QApplication>
#include <QButtonGroup>
#include <QDir>
#include <QDockWidget>
#include <QEventLoop>
#include <QFile>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMap>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScrollArea>
#include <QShortcut>
#include <QShortcutEvent>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <functional>
#include <utility>

namespace gallery {
namespace {

using namespace vizkit::fluent;
using C = FluentColor;
using Id = FluentIcons::Id;
using T = FluentTokens;
using S = FluentSpace;
using Text = FluentTextStyle;
using Draw = FluentStyleHelper;

QColor color(C token) { return FluentTheme::instance().tokens().color(token); }
int space(S value) { return T::space(value); }

template<class Widget, class Action>
auto tourAction(QScrollArea* scroll, bool& ready, Action action, const QString& name = {})
{
    return [scroll, &ready, action, name] {
        auto* widget = scroll->widget()->findChild<Widget*>(name);
        ready = widget && action(widget);
    };
}

void tourKey(QWidget* widget, int key, const QString& text = {})
{
    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, text);
    QApplication::sendEvent(widget, &press);
}

FluentLabel* label(const QString& text, Text style = Text::Body1,
                   FluentLabel::Tone tone = FluentLabel::Tone::Default)
{
    auto* item = new FluentLabel(text);
    item->setTextStyle(style);
    item->setTone(tone);
    item->setWordWrap(true);
    return item;
}

class GalleryTile final : public QAbstractButton
{
public:
    GalleryTile(const QString& title, const QString& description, Id icon, QWidget* parent = nullptr)
        : QAbstractButton(parent), description_(description), icon_(icon),
          control_(new FluentControl(this))
    {
        setText(title);
        setAccessibleName(title);
        setAccessibleDescription(description);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }

    static int preferredWidth() { return 2 * T::minimumFieldWidth() + space(S::L); }
    QSize sizeHint() const override { return QSize(preferredWidth(), cardHeight()); }
    QSize minimumSizeHint() const override { return QSize(T::minimumFieldWidth(), cardHeight()); }
    bool keyboardFocused() const { return control_->focusVisible(); }

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const auto& tokens = FluentTheme::instance().tokens();
        const int corner = T::radius(FluentRadius::XLarge);
        const auto back = color(isDown() ? C::NeutralBackground1Pressed :
                                control_->hovered() ? C::NeutralBackground1Hover : C::NeutralBackground1);
        const QRect bounds = rect();
        Draw::roundedRect(p, bounds, corner, back, color(C::NeutralStroke2));
        paintCard(p);
        if (control_->focusVisible())
            Draw::focusRing(p, bounds, corner, tokens);
    }

private:
    static int cardHeight()
    {
        return space(S::L) + T::iconSize(FluentSize::Large) + space(S::Sn) +
               space(S::Xs) + T::typography(Text::Body1Strong).lineHeight + space(S::Xxs) +
               2 * T::typography(Text::Caption1).lineHeight + space(S::M);
    }

    void paintCard(QPainter& p)
    {
        const int inset = space(S::L);
        const int edge = T::iconSize(FluentSize::Large);
        const auto brand = color(C::BrandForeground1);
        const QRect badge(inset, inset, edge + space(S::Sn), edge + space(S::Sn));
        Draw::roundedRect(p, badge, T::radius(FluentRadius::Large), color(C::BrandSubtleBackground));
        FluentIcons::paint(p, Draw::centered(badge, QSizeF(edge, edge)), icon_, brand);
        FluentIcons::paint(p, QRectF(width() - inset - edge, inset + space(S::Xs), edge, edge),
                           Id::ArrowRight, color(C::NeutralForeground3));
        p.setFont(T::font(Text::Body1Strong));
        p.setPen(color(C::NeutralForeground1));
        const QRect title(inset, badge.bottom() + 1 + space(S::Xs), width() - 2 * inset,
                          T::typography(Text::Body1Strong).lineHeight);
        p.drawText(title, Qt::AlignLeft | Qt::AlignVCenter,
                   Draw::elide(p.fontMetrics(), text(), title.width()));
        p.setFont(T::font(Text::Caption1));
        p.setPen(color(C::NeutralForeground2));
        const int top = title.bottom() + 1 + space(S::Xxs);
        const QRect description(inset, top, width() - 2 * inset, height() - top - space(S::M));
        p.drawText(description, Qt::AlignLeft | Qt::TextWordWrap, description_);
    }

    QString description_;
    Id icon_;
    FluentControl* control_;
};

void GalleryTile::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (!event->isAutoRepeat())
            click();
        event->accept();
        return;
    }
    QAbstractButton::keyPressEvent(event);
}

class GalleryBanner final : public QWidget
{
public:
    explicit GalleryBanner(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(150);
        new FluentControl(this);
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(24, 20, 20, 20);
        auto* copy = new QVBoxLayout;
        copy->setSpacing(6);
        copy->addStretch();
        copy->addWidget(label(QStringLiteral("Fluent 控件库"), Text::Title1));
        copy->addWidget(label(QStringLiteral("浏览桌面控件，或按 Ctrl+F 查找。"), Text::Body2,
                              FluentLabel::Tone::Secondary));
        copy->addStretch();
        layout->addLayout(copy, 4);
        layout->addStretch(2);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& tokens = FluentTheme::instance().tokens();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int radius = T::radius(FluentRadius::XLarge);
        QPainterPath clip;
        clip.addRoundedRect(rect(), radius, radius);
        p.setClipPath(clip);
        QLinearGradient wash(QPointF(0, height()), QPointF(width(), 0));
        wash.setColorAt(0, color(C::NeutralBackground1));
        wash.setColorAt(1, color(C::BrandSubtleBackground));
        p.fillRect(rect(), wash);
        const QRectF panel(width() - width() * 0.27 - 22, 24, width() * 0.27, height() - 48);
        Draw::shadow(p, panel.translated(12, 8), radius, FluentElevation::Level8, tokens);
        Draw::roundedRect(p, panel.translated(12, 8), radius, color(C::BrandSubtleBackgroundHover));
        Draw::roundedRect(p, panel, radius, color(C::NeutralBackground1), color(C::NeutralStroke2));
        const int edge = space(S::Xxl);
        const qreal left = panel.left() + space(S::M);
        const QRectF badge(left, panel.top() + space(S::M), edge, edge);
        const auto accent = color(C::CompoundBrandBackground);
        Draw::roundedRect(p, badge, radius, accent);
        FluentIcons::paint(p, Draw::centered(badge, QSizeF(17, 17)), Id::Grid,
                           T::contrastingForeground(accent));
        const qreal x = badge.right() + space(S::Sn);
        Draw::roundedRect(p, QRectF(x, badge.top() + 3, qMax(qreal(0), panel.right() - x - 12), 5),
                          3, color(C::NeutralStroke1));
        Draw::roundedRect(p, QRectF(x, badge.top() + 14, qMax(qreal(0), (panel.right() - x) * 0.55), 4),
                          2, color(C::NeutralStroke2));
        const auto track = panel.adjusted(space(S::M), panel.height() - 25, -space(S::M), -20);
        Draw::roundedRect(p, track, 3, color(C::NeutralStroke2));
        Draw::roundedRect(p, QRectF(track.topLeft(), QSizeF(track.width() * 0.63, track.height())),
                          3, color(C::CompoundBrandBackground));
        p.setClipping(false);
        Draw::roundedRect(p, rect(), radius, QColor(), color(C::NeutralStroke2));
    }
};

QScrollArea* scroller(QWidget* parent)
{
    auto* scroll = new FluentScrollArea(parent);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return scroll;
}

bool nonBlank(const QImage& image)
{
    if (image.isNull())
        return false;
    const auto origin = image.pixel(0, 0);
    for (int y = 0; y < image.height(); y += 3) {
        for (int x = 0; x < image.width(); x += 3) {
            if (image.pixel(x, y) != origin)
                return true;
        }
    }
    return false;
}

} // namespace

GalleryWindow::GalleryWindow(QWidget* parent)
    : QWidget(parent), search_(new FluentSearchBox(this))
{
    setWindowTitle(QStringLiteral("VizKit Fluent 控件库"));
    setMinimumSize(880, 580);
    resize(1180, 840);
    setAutoFillBackground(true);
    auto* main = new QVBoxLayout(this);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);

    auto* bar = new QHBoxLayout;
    bar->setContentsMargins(16, 10, 20, 10);
    bar->setSpacing(6);
    auto* mark = new FluentBadge;
    mark->setIconName(FluentIcons::name(Id::Grid));
    mark->setShape(FluentBadge::Shape::Rounded);
    mark->setStatus(FluentStatus::Brand);
    mark->setControlSize(FluentSize::Small);
    bar->addWidget(mark);
    bar->addWidget(label(QStringLiteral("VizKit Fluent 控件库"), Text::Body1Strong));
    bar->addStretch();
    search_->setPlaceholderText(QStringLiteral("搜索控件"));
    search_->setAccessibleName(QStringLiteral("搜索控件"));
    search_->setAccessibleDescription(QStringLiteral("输入文字筛选控件，按 Enter 打开首个结果。"));
    search_->setObjectName(QStringLiteral("gallery-search"));
    search_->setMaximumWidth(400);
    bar->addWidget(search_, 1);
    bar->addStretch();
    auto* themeGroup = new QButtonGroup(this);
    const struct { const char* name; Id icon; FluentTheme::Mode mode; } themes[] = {
        {"Light", Id::Sun, FluentTheme::Mode::Light}, {"Dark", Id::Moon, FluentTheme::Mode::Dark},
        {"System", Id::Monitor, FluentTheme::Mode::System}
    };
    for (const auto& entry : themes) {
        auto* toggle = new FluentToggleButton(tr(entry.name), this);
        toggle->setAppearance(FluentButton::Appearance::Subtle);
        toggle->setIconName(FluentIcons::name(entry.icon));
        themeGroup->addButton(toggle);
        themeButtons_.append(toggle);
        bar->addWidget(toggle);
        const auto mode = entry.mode;
        connect(toggle, &FluentButton::clicked, this, [mode] { FluentTheme::instance().setMode(mode); });
    }
    accent_ = new FluentButton(tr("Accent"), this);
    accent_->setIconName(FluentIcons::name(Id::Palette));
    accent_->setAppearance(FluentButton::Appearance::Outline);
    accent_->setAccessibleDescription(QStringLiteral("在蓝色、紫色和青绿色之间切换"));
    connect(accent_, &FluentButton::clicked, this, &GalleryWindow::cycleAccent);
    bar->addSpacing(space(S::Xs));
    bar->addWidget(accent_);
    main->addLayout(bar);

    navigation_ = new FluentNavigationView(this);
    scroll_ = scroller(navigation_);
    scroll_->viewport()->installEventFilter(this);
    main->addWidget(navigation_, 1);
    navigation_->addItem(QStringLiteral("首页"), FluentIcons::name(Id::Home), scroll_);
    navigation_->addHeader(QStringLiteral("控件"));
    for (const auto& category : categories())
        navigation_->addItem(GalleryChinese::caption(category.name), FluentIcons::name(category.icon));
    const int settings = navigation_->addFooterItem(QStringLiteral("设置"), FluentIcons::name(Id::Settings));
    connect(navigation_, &FluentNavigationView::itemInvoked, this, [this, settings](int index) {
        const QSignalBlocker blocker(search_);
        search_->clear();
        if (index == settings)
            openSettings();
        else
            openHome(index == 0 ? QString() : QString::fromUtf8(categories().at(index - 1).name));
    });
    connect(search_, &FluentSearchBox::textChanged, this, [this] { openHome(); });
    connect(search_, &FluentSearchBox::searchRequested, this, [this](const QString& query) {
        if (!query.trimmed().isEmpty() && firstResult_)
            openPage(*firstResult_, true);
    });
    auto* find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        search_->setFocus(Qt::ShortcutFocusReason);
        search_->selectAll();
    });

    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, &GalleryWindow::applyTheme);
    openHome();
    applyTheme();
}

void GalleryWindow::applyTheme()
{
    const auto& tokens = FluentTheme::instance().tokens();
    auto palette = tokens.widgetPalette();
    setPalette(palette);
    palette.setColor(QPalette::Window, tokens.color(C::NeutralBackground3));
    scroll_->setPalette(palette);
    if (scroll_->widget())
        scroll_->widget()->setPalette(palette);
    syncThemeButtons();
}

void GalleryWindow::syncThemeButtons()
{
    using Mode = FluentTheme::Mode;
    const auto mode = FluentTheme::instance().mode();
    themeButtons_.at(mode == Mode::Light ? 0 : mode == Mode::Dark ? 1 : 2)->setChecked(true);
}

void GalleryWindow::cycleAccent()
{
    const QColor accents[] = {QColor(), QColor("#7446ab"), QColor("#137b73")};
    const QString names[] = {tr("Accent"), tr("Violet"), tr("Teal")};
    accentIndex_ = (accentIndex_ + 1) % 3;
    FluentTheme::instance().setAccent(accents[accentIndex_]);
    accent_->setText(names[accentIndex_]);
}

QVBoxLayout* GalleryWindow::replaceContent()
{
    tileGrids_.clear();
    tileColumns_ = 0;
    firstResult_ = nullptr;
    if (auto* old = scroll_->takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    auto* page = new QWidget;
    auto palette = FluentTheme::instance().tokens().widgetPalette();
    palette.setColor(QPalette::Window, color(C::NeutralBackground3));
    page->setPalette(palette);
    page->setAutoFillBackground(true);
    auto* layout = new QVBoxLayout(page);
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    layout->setContentsMargins(28, 16, 28, 24);
    layout->setSpacing(12);
    scroll_->setWidget(page);
    return layout;
}

bool GalleryWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == scroll_->viewport() && event->type() == QEvent::Resize)
        reflowTiles();
    return QWidget::eventFilter(watched, event);
}

void GalleryWindow::reflowTiles()
{
    if (tileGrids_.isEmpty())
        return;
    const auto margins = scroll_->widget()->layout()->contentsMargins();
    const int available = scroll_->viewport()->width() - margins.left() - margins.right();
    const int gap = space(S::Mn);
    const int columns = qBound(1, (available + gap) / (GalleryTile::preferredWidth() + gap), 3);
    if (columns == tileColumns_)
        return;
    tileColumns_ = columns;
    for (auto* grid : tileGrids_) {
        QVector<QLayoutItem*> tiles;
        while (grid->count())
            tiles.append(grid->takeAt(0));
        for (int column = 0; column < 3; ++column)
            grid->setColumnStretch(column, column < columns ? 1 : 0);
        for (int i = 0; i < tiles.size(); ++i)
            grid->addItem(tiles.at(i), i / columns, i % columns);
    }
}

void GalleryWindow::selectNavigation(const QString& category)
{
    for (int i = 0; i < categories().size(); ++i) {
        if (category == QString::fromUtf8(categories().at(i).name)) {
            navigation_->setCurrentIndex(i + 1);
            return;
        }
    }
    navigation_->setCurrentIndex(0);
}

void GalleryWindow::openHome(const QString& category)
{
    selectNavigation(category);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* layout = replaceContent();
    const auto query = search_->text().trimmed();
    if (category.isEmpty() && query.isEmpty()) {
        layout->addWidget(new GalleryBanner);
    } else {
        const auto heading = query.isEmpty() ? GalleryChinese::caption(category.toUtf8().constData())
                                             : QStringLiteral("搜索结果");
        layout->addWidget(label(heading, Text::Title1));
    }
    visibleCards_ = 0;
    for (const auto& group : categories()) {
        const auto groupKey = QString::fromUtf8(group.name);
        if (!category.isEmpty() && category != groupKey)
            continue;
        const auto groupName = GalleryChinese::caption(group.name);
        auto* grid = new QGridLayout;
        grid->setSpacing(space(S::Mn));
        int count = 0;
        for (const auto& page : pages()) {
            if (QString::fromUtf8(page.category) != groupKey)
                continue;
            const auto pageName = QString::fromUtf8(page.name);
            const auto description = GalleryChinese::caption(page.description);
            if (!query.isEmpty() && !pageName.contains(query, Qt::CaseInsensitive) &&
                !description.contains(query, Qt::CaseInsensitive) && !groupName.contains(query, Qt::CaseInsensitive) &&
                !groupKey.contains(query, Qt::CaseInsensitive) &&
                !QString::fromUtf8(page.keywords).contains(query, Qt::CaseInsensitive)) {
                continue;
            }
            auto* card = new GalleryTile(pageName, description, page.icon);
            card->setObjectName(QString::fromLatin1(page.id));
            grid->addWidget(card, count / 3, count % 3);
            const auto* entry = &page;
            if (!firstResult_)
                firstResult_ = entry;
            connect(card, &QAbstractButton::clicked, this, [this, entry, card] { openPage(*entry, card->keyboardFocused()); });
            ++count;
        }
        if (count) {
            if (category != groupKey)
                layout->addWidget(label(groupName, Text::Subtitle1));
            layout->addLayout(grid);
            tileGrids_.append(grid);
            visibleCards_ += count;
        } else {
            delete grid;
        }
    }
    if (!visibleCards_)
        layout->addWidget(label(QStringLiteral("找不到匹配的控件。"), Text::Body1, FluentLabel::Tone::Secondary));
    layout->addStretch();
    reflowTiles();
    layout->activate();
}

void GalleryWindow::openPage(const GalleryPage& page, bool keyboard)
{
    const auto category = QString::fromUtf8(page.category);
    selectNavigation(category);
    auto* layout = replaceContent();
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    const auto backText = QStringLiteral("返回%1").arg(GalleryChinese::caption(page.category));
    auto* back = new FluentButton(QString(backText).replace(QLatin1Char('&'), QStringLiteral("&&")));
    back->setIconName(FluentIcons::name(Id::ArrowLeft));
    back->setAppearance(FluentButton::Appearance::Subtle);
    back->setAccessibleName(backText);
    layout->addWidget(back, 0, Qt::AlignLeft);
    const auto id = QString::fromLatin1(page.id);
    connect(back, &FluentButton::clicked, this, [this, category, id] {
        openHome(search_->text().trimmed().isEmpty() ? category : QString());
        if (auto* tile = scroll_->widget()->findChild<QAbstractButton*>(id)) {
            tile->show();
            tile->setFocus(Qt::TabFocusReason);
            scroll_->ensureWidgetVisible(tile);
        }
    });
    layout->addWidget(label(QString::fromUtf8(page.name), Text::Title1));
    layout->addWidget(label(GalleryChinese::caption(page.description), Text::Body2, FluentLabel::Tone::Secondary));
    page.factory(layout);
    layout->addStretch();
    layout->activate();
    if (keyboard) {
        back->show();
        back->setFocus(Qt::ShortcutFocusReason);
    }
}

void GalleryWindow::openSettings()
{
    auto* layout = replaceContent();
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(label(QStringLiteral("设置"), Text::Title1));
    auto* motion = new FluentSwitch(QStringLiteral("减少动画"));
    motion->setChecked(FluentTheme::instance().reduceMotion());
    connect(motion, &QAbstractButton::toggled, &FluentTheme::instance(), &FluentTheme::setReduceMotion);
    layout->addWidget(motion, 0, Qt::AlignLeft);
    layout->addStretch();
}

bool GalleryWindow::captureTour(const QString& outputDirectory, const QString& clip)
{
    const QDir directory(outputDirectory);
    if (!QDir().mkpath(directory.absolutePath()))
        return false;

    resize(1180, 780);
    themeButtons_.at(0)->click();
    if (auto* focused = QApplication::focusWidget())
        focused->clearFocus();

    static constexpr int fps = 12;
    using Action = std::function<void()>;
    QMap<int, Action> actions;
    const auto at = [&actions](double seconds, Action action) {
        actions.insert(qRound(seconds * fps), std::move(action));
    };
    bool ready = true;
    QPointer<QWidget> popup;
    const auto closePopup = [&popup] {
        if (popup)
            popup->hide();
        popup.clear();
    };
    const auto pageAt = [this, &at, &ready, &closePopup](double seconds, const char* id) {
        at(seconds, [this, &ready, &closePopup, id] {
            closePopup();
            for (const auto& page : pages()) {
                if (qstrcmp(page.id, id) == 0) {
                    openPage(page);
                    return;
                }
            }
            ready = false;
        });
    };
    const auto pickerName = QStringLiteral("gallery-picker-sample");
    const auto showCombo = [&] {
        if (auto* combo = scroll_->widget()->findChild<FluentComboBox*>(pickerName)) {
            combo->showPopup();
            popup = combo->findChild<FluentPopupSurface*>();
        }
        ready = popup && popup->isVisible();
    };
    const auto typeFilter = [&](const QString& text) {
        auto* editor = scroll_->widget()->findChild<FluentAutoComplete*>(pickerName);
        if (!editor) {
            ready = false;
            return;
        }
        editor->insert(text);
        editor->showPopup();
        popup = editor->findChild<FluentPopupSurface*>();
        ready = popup && popup->isVisible();
    };
    const auto zoomLine = [&] {
        auto* chart = scroll_->widget()->findChild<FluentLineChart*>();
        if (!chart) {
            ready = false;
            return;
        }
        const QPoint point = chart->rect().center();
        QWheelEvent wheel(point, chart->mapToGlobal(point), {}, QPoint(0, 240),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(chart, &wheel);
        ready = wheel.isAccepted();
    };
    const auto moreChartsAt = [&pageAt](double start, double interval) {
        pageAt(start, "area-chart");
        pageAt(start + interval, "bar-chart");
        pageAt(start + 2 * interval, "scatter-chart");
        pageAt(start + 3 * interval, "pie-chart");
        pageAt(start + 4 * interval, "sparkline");
    };

    double duration = 8;
    if (clip == QStringLiteral("home")) {
        at(2, [this] { openHome(QStringLiteral("Collections")); });
        at(3.5, [this, &ready] {
            auto* shortcut = findChild<QShortcut*>(QString(), Qt::FindDirectChildrenOnly);
            if (!shortcut) {
                ready = false;
                return;
            }
            QShortcutEvent find(shortcut->key(), shortcut->id());
            QApplication::sendEvent(shortcut, &find);
        });
        at(4, [this] { search_->insert(QStringLiteral("Spin")); });
        at(4.5, [this] { search_->insert(QStringLiteral("Box")); });
        at(6, [this, &ready] {
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(search_, &enter);
            ready = scroll_->widget()->findChild<FluentSpinBox*>() != nullptr;
        });
    } else if (clip == QStringLiteral("collections")) {
        pageAt(0, "data-grid");
        at(1.5, [this, &ready] {
            auto* grid = scroll_->widget()->findChild<FluentDataGrid*>();
            ready = grid != nullptr;
            if (grid)
                grid->selectRow(4);
        });
        pageAt(3.5, "tree-view");
        at(5, [this, &ready] {
            auto* tree = scroll_->widget()->findChild<FluentTreeView*>();
            ready = tree != nullptr;
            if (tree)
                tree->expand(tree->model()->index(1, 0));
        });
    } else if (clip == QStringLiteral("inputs")) {
        duration = 9;
        pageAt(0, "text-input");
        pageAt(2, "combo-box");
        at(3, showCombo);
        pageAt(5, "auto-complete");
        at(5.5, [this, &pickerName] {
            if (auto* editor = scroll_->widget()->findChild<FluentAutoComplete*>(pickerName)) {
                editor->setFocus();
                editor->clear();
            }
        });
        at(6, [&] { typeFilter(QStringLiteral("pa")); });
        at(7, [&] { typeFilter(QStringLiteral("per")); });
    } else if (clip == QStringLiteral("dialogs")) {
        duration = 9;
        pageAt(0, "flyout");
        at(1, [&] {
            auto* content = scroll_->widget();
            auto* trigger = content->findChild<QAbstractButton*>(QStringLiteral("gallery-surface-trigger"));
            if (trigger) {
                trigger->click();
                popup = content->findChild<QWidget*>(QStringLiteral("gallery-surface-capture"));
            }
            ready = popup && popup->isVisible();
        });
        pageAt(3.25, "info-bar");
        pageAt(6.25, "command-bar");
    } else if (clip == QStringLiteral("charts-line")) {
        duration = 9;
        pageAt(0, "line-chart");
        at(1.25, zoomLine);
        at(2.25, zoomLine);
        pageAt(4, "realtime-chart");
    } else if (clip == QStringLiteral("charts-more")) {
        duration = 10;
        moreChartsAt(0, 2);
    } else if (clip == QStringLiteral("theme")) {
        at(2, [this] { themeButtons_.at(1)->click(); });
        at(4.25, [this] { accent_->click(); });
        at(6.25, [this] { accent_->click(); });
    } else if (clip == QStringLiteral("log-console")) {
        duration = 9;
        pageAt(0, "log-console");
        const auto generate = tourAction<FluentButton>(scroll_, ready, [](FluentButton* button) {
            button->click();
            return true;
        }, QStringLiteral("gallery-log-generate"));
        at(1, tourAction<FluentSpinBox>(scroll_, ready, [](FluentSpinBox* rate) {
            rate->setValue(10);
            return true;
        }));
        at(1.25, generate);
        at(3.75, generate);
        at(4, tourAction<FluentLogConsole>(scroll_, ready, [](FluentLogConsole* console) {
            using Level = FluentLogConsole::Level;
            console->setLevelVisible(Level::Trace, false);
            console->setLevelVisible(Level::Debug, false);
            console->setLevelVisible(Level::Info, false);
            return console->matchCount() > 1;
        }));
        const auto nextMatch = tourAction<FluentLogConsole>(scroll_, ready, [](FluentLogConsole* console) {
            const int previous = console->currentMatch();
            console->nextMatch();
            return console->currentMatch() != previous;
        });
        at(5.5, nextMatch);
        at(7.25, nextMatch);
    } else if (clip == QStringLiteral("unit-inputs")) {
        duration = 9;
        pageAt(0, "unit-inputs");
        const auto units = QStringLiteral("gallery-display-unit-length");
        at(1, tourAction<FluentComboBox>(scroll_, ready, [&popup](FluentComboBox* combo) {
            combo->showPopup();
            popup = combo->findChild<FluentPopupSurface*>();
            return popup && popup->isVisible();
        }, units));
        at(2, tourAction<FluentComboBox>(scroll_, ready, [&closePopup](FluentComboBox* combo) {
            auto* model = combo->model();
            const auto match = model->match(model->index(0, 0), Qt::DisplayRole,
                                            QStringLiteral("m"), 1, Qt::MatchExactly);
            if (match.isEmpty())
                return false;
            combo->setCurrentIndex(match.first().row());
            closePopup();
            return combo->currentText() == QStringLiteral("m");
        }, units));
        for (int step = 1; step <= 4; ++step) {
            at(3 + step * 0.25, tourAction<FluentRangeSlider>(scroll_, ready, [step](FluentRangeSlider* slider) {
                slider->setLowerValue(25 + step * 5);
                return true;
            }));
            at(4.25 + step * 0.25, tourAction<FluentRangeSlider>(scroll_, ready, [step](FluentRangeSlider* slider) {
                slider->setUpperValue(70 + step * 5);
                return true;
            }));
        }
        const auto propertyEditor = [](FluentPropertyGrid* grid) -> FluentUnitSpinBox* {
            auto* row = grid->findChild<QWidget*>(QStringLiteral("fluent-property-distance"));
            return row ? row->findChild<FluentUnitSpinBox*>() : nullptr;
        };
        at(6, tourAction<FluentPropertyGrid>(scroll_, ready, [this, propertyEditor](FluentPropertyGrid* grid) {
            const auto editor = propertyEditor(grid);
            if (!editor)
                return false;
            scroll_->ensureWidgetVisible(grid);
            editor->setFocus();
            editor->selectAll();
            tourKey(editor, 0, QStringLiteral("1850 m"));
            return true;
        }));
        at(7.25, tourAction<FluentPropertyGrid>(scroll_, ready, [propertyEditor](FluentPropertyGrid* grid) {
            const auto editor = propertyEditor(grid);
            if (!editor)
                return false;
            tourKey(editor, Qt::Key_Return);
            return grid->value(QStringLiteral("distance")).toDouble() == 1850.0;
        }));
    } else if (clip == QStringLiteral("window-chrome")) {
        duration = 9;
        pageAt(0, "window-chrome");
        const auto toggleProgress = tourAction<FluentButton>(scroll_, ready, [](FluentButton* button) {
            button->click();
            return true;
        }, QStringLiteral("gallery-progress-mode"));
        at(1.5, toggleProgress);
        at(3.5, toggleProgress);
        at(5.25, tourAction<FluentTitleBar>(scroll_, ready, [](FluentTitleBar* title) {
            auto* search = qobject_cast<FluentSearchBox*>(title->centerWidget());
            if (!search)
                return false;
            search->setFocus();
            search->insert(QStringLiteral("笔记"));
            tourKey(search, Qt::Key_Return);
            return true;
        }));
        at(7, tourAction<FluentTitleBar>(scroll_, ready, [](FluentTitleBar* title) {
            title->maximizeButton()->click();
            return true;
        }));
    } else if (clip == QStringLiteral("timeline")) {
        duration = 9;
        pageAt(0, "timeline");
        at(1, tourAction<FluentTimeline>(scroll_, ready, [](FluentTimeline* timeline) {
            timeline->speedChanged(8);
            tourKey(timeline, Qt::Key_Space);
            return timeline->isPlaying();
        }));
        const auto scrub = [this, &at, &ready](double seconds, QEvent::Type type, qint64 time) {
            at(seconds, tourAction<FluentTimeline>(scroll_, ready, [type, time](FluentTimeline* timeline) {
                const QPointF point(timeline->positionForTime(time), timeline->trackRect().center().y());
                const auto button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
                const auto buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
                QMouseEvent event(type, point, button, buttons, Qt::NoModifier);
                QApplication::sendEvent(timeline, &event);
                return event.isAccepted();
            }));
        };
        scrub(4.25, QEvent::MouseButtonPress, 150000);
        scrub(4.5, QEvent::MouseMove, 172000);
        scrub(4.75, QEvent::MouseMove, 194000);
        scrub(5, QEvent::MouseButtonRelease, 194000);
        at(7.75, tourAction<FluentTimeline>(scroll_, ready, [](FluentTimeline* timeline) {
            tourKey(timeline, Qt::Key_Space);
            return !timeline->isPlaying() && timeline->currentTime() > 194000;
        }));
    } else if (clip == QStringLiteral("dock")) {
        duration = 9;
        pageAt(0, "dock-layout");
        const auto properties = QStringLiteral("properties");
        at(1.5, tourAction<FluentDockManager>(scroll_, ready, [&popup, properties](FluentDockManager* host) {
            if (!host->floatPanel(properties, true))
                return false;
            auto* panel = host->panel(properties);
            panel->resize(270, 150);
            panel->move(host->mapToGlobal(QPoint(host->width() / 2, 75)));
            popup = panel;
            return panel->isFloating() && panel->isVisible();
        }));
        at(4, tourAction<FluentDockManager>(scroll_, ready, [&popup, properties](FluentDockManager* host) {
            popup.clear();
            return host->movePanel(properties, FluentDockManager::Area::Left);
        }));
        at(6.5, tourAction<FluentDockManager>(scroll_, ready, [properties](FluentDockManager* host) {
            return host->tabify(QStringLiteral("interface"), properties);
        }));
    } else if (clip.isEmpty()) {
        duration = 36;
        pageAt(3, "data-grid");
        pageAt(6, "tree-view");
        pageAt(9, "combo-box");
        at(10, showCombo);
        pageAt(12, "navigation-view");
        pageAt(14, "info-bar");
        at(16, [this] { themeButtons_.at(1)->click(); });
        at(17, [this] { openHome(); });
        at(18, [this] { accent_->click(); });
        pageAt(20, "line-chart");
        pageAt(23, "realtime-chart");
        moreChartsAt(26, 2);
    } else {
        return false;
    }

    const int totalFrames = qRound(duration * fps);
    int frame = 0;
    const auto runAction = [&] {
        const auto action = actions.constFind(frame);
        if (action != actions.cend())
            action.value()();
    };
    QEventLoop loop;
    QTimer timer;
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, &loop, [&] {
        if (!ready) {
            loop.exit(1);
            return;
        }

        auto image = grab();
        if (popup && popup->isVisible()) {
            QPainter painter(&image);
            painter.drawPixmap(mapFromGlobal(popup->mapToGlobal(QPoint())), popup->grab());
        }
        const auto fileName = QStringLiteral("frame-%1.png").arg(frame, 4, 10, QLatin1Char('0'));
        if (!image.save(directory.filePath(fileName))) {
            loop.exit(1);
            return;
        }
        if (++frame == totalFrames)
            loop.quit();
        else
            runAction();
    });
    runAction();
    timer.start(1000 / fps);
    return loop.exec() == 0 && frame == totalFrames;
}

bool GalleryWindow::captureAll(const QString& outputDirectory)
{
    QDir directory(outputDirectory);
    if (!QDir().mkpath(directory.absolutePath()))
        return false;
    QFile report(directory.filePath(QStringLiteral("motion-check.txt")));
    if (!report.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream evidence(&report);
    auto& theme = FluentTheme::instance();
    const auto original = theme.mode();
    const auto originalMotion = theme.reduceMotion();
    const auto originalAccent = theme.accent();
    theme.setReduceMotion(true);
    activateWindow();
    QApplication::processEvents();
    bool ok = true;
    const auto check = [&evidence, &ok](bool passed, const char* behavior) {
        evidence << (passed ? "PASS " : "FAIL ") << behavior << '\n';
        ok = ok && passed;
    };
    search_->setText(QStringLiteral("  spinbox "));
    check(visibleCards_ == 3, "Search matches component names");
    search_->setText(QStringLiteral("FluentUnitSpinBox"));
    check(visibleCards_ == 1 && firstResult_ && qstrcmp(firstResult_->id, "unit-inputs") == 0,
          "Search matches the unit input class name");
    search_->setText(QStringLiteral("调整列宽"));
    check(visibleCards_ == 1 && firstResult_ && qstrcmp(firstResult_->id, "data-grid") == 0,
          "Search matches Chinese page descriptions");
    search_->setText(QStringLiteral("集合"));
    const auto collectionCount = std::count_if(pages().cbegin(), pages().cend(), [](const GalleryPage& page) {
        return qstrcmp(page.category, "Collections") == 0;
    });
    check(visibleCards_ == collectionCount, "Search matches Chinese category names");
    search_->setText(QStringLiteral("DataTable"));
    check(visibleCards_ == 1 && firstResult_ && qstrcmp(firstResult_->id, "data-grid") == 0,
          "Search matches component aliases");
    auto* result = scroll_->widget()->findChild<QAbstractButton*>(QStringLiteral("data-grid"));
    check(result && result->accessibleName() == QStringLiteral("DataGrid") &&
          !result->accessibleDescription().isEmpty(), "Search result exposes its name and description");
    search_->setFocus(Qt::ShortcutFocusReason);
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(search_, &enter);
    check(scroll_->widget()->findChild<FluentDataGrid*>(), "Enter opens the first result page");
    check(QApplication::focusWidget() && QApplication::focusWidget()->accessibleName() == QStringLiteral("返回集合"),
          "Opened result page receives keyboard focus");
    if (auto* back = qobject_cast<FluentButton*>(QApplication::focusWidget())) {
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier);
        QApplication::sendEvent(back, &press);
        QApplication::sendEvent(back, &release);
    }
    result = scroll_->widget()->findChild<QAbstractButton*>(QStringLiteral("data-grid"));
    check(result && result->hasFocus(), "Back restores focus to the matching card");
    search_->setText(QStringLiteral("No such sample"));
    check(visibleCards_ == 0 && !firstResult_, "An unmatched search shows no cards");
    search_->setText(QStringLiteral("timeseries"));
    check(visibleCards_ == 1 && firstResult_ && qstrcmp(firstResult_->id, "line-chart") == 0,
          "Search matches chart keywords");
    search_->clear();
    check(visibleCards_ == pages().size(), "Home lists every registered page");
    const auto normalSize = size();
    resize(minimumSize());
    QApplication::processEvents();
    check(tileColumns_ == 2, "Home fits two columns at minimum window width");
    resize(normalSize);
    QApplication::processEvents();
    check(tileColumns_ == 3, "Home restores three columns at default window width");
    for (int i = 0; i < themeButtons_.size(); ++i) {
        themeButtons_.at(i)->click();
        const auto mode = i == 0 ? FluentTheme::Mode::Light : i == 1 ? FluentTheme::Mode::Dark : FluentTheme::Mode::System;
        check(theme.mode() == mode && themeButtons_.at(i)->isChecked(), "Theme toggle updates the singleton");
    }
    const auto base = color(C::BrandBackground);
    accent_->click();
    const auto alternate = color(C::BrandBackground);
    check(theme.accent().isValid() && alternate != base, "Accent toggle selects violet");
    accent_->click();
    check(theme.accent().isValid() && color(C::BrandBackground) != alternate, "Accent toggle selects teal");
    accent_->click();
    check(!theme.accent().isValid() && color(C::BrandBackground) == base, "Accent toggle restores the default");
    theme.setAccent(originalAccent);
    if (auto* focused = QApplication::focusWidget())
        focused->clearFocus();
    const auto capture = [&directory, &evidence](QWidget* widget, const QString& id) {
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        const auto image = widget->grab().toImage();
        const auto dpr = image.devicePixelRatio();
        const bool correctSize = qAbs(image.width() - dpr * widget->width()) <= 1 &&
                                 qAbs(image.height() - dpr * widget->height()) <= 1;
        if (correctSize && nonBlank(image) && image.save(directory.filePath(id + QStringLiteral(".png")))) {
            evidence << id << " " << image.width() << "x" << image.height() << " @ " << dpr << " DPR\n";
            evidence.flush();
            return true;
        }
        evidence << "Failed to capture " << id << '\n';
        return false;
    };
    for (auto mode : {FluentTheme::Mode::Light, FluentTheme::Mode::Dark}) {
        const QString suffix = mode == FluentTheme::Mode::Light ? QStringLiteral("-light") : QStringLiteral("-dark");
        theme.setMode(mode);
        openHome();
        const auto* firstCard = scroll_->widget()->findChild<QAbstractButton*>(QStringLiteral("button"));
        if (!firstCard || firstCard->height() < firstCard->minimumSizeHint().height()) {
            evidence << "Home card layout is compressed" << suffix << '\n';
            ok = false;
        }
        ok = capture(this, QStringLiteral("gallery") + suffix) && ok;
        ok = capture(scroll_->widget(), QStringLiteral("home") + suffix) && ok;
        for (const auto& page : pages()) {
            openPage(page);
            ok = capture(scroll_->widget(), QString::fromLatin1(page.id) + suffix) && ok;
            auto* trigger = scroll_->widget()->findChild<QAbstractButton*>(QStringLiteral("gallery-surface-trigger"));
            if (trigger) {
                scroll_->ensureWidgetVisible(trigger);
                trigger->click();
                QApplication::processEvents();
                auto* surface = findChild<QWidget*>(QStringLiteral("gallery-surface-capture"));
                if (surface && surface->isVisible()) {
                    ok = capture(surface, QString::fromLatin1(page.id) + QStringLiteral("-surface") + suffix) && ok;
                    if (auto* toast = qobject_cast<FluentToast*>(surface))
                        toast->dismiss();
                    else
                        surface->close();
                } else {
                    evidence << "Surface did not show " << page.id << suffix << '\n';
                    ok = false;
                }
            }
            auto* sample = scroll_->widget()->findChild<QWidget*>(QStringLiteral("gallery-picker-sample"));
            if (!sample)
                continue;
            scroll_->ensureWidgetVisible(sample);
            sample->setFocus(Qt::OtherFocusReason);
            if (auto* combo = qobject_cast<FluentComboBox*>(sample))
                combo->showPopup();
            else if (auto* editor = qobject_cast<FluentAutoComplete*>(sample))
                editor->showPopup();
            auto* popup = sample->findChild<FluentPopupSurface*>();
            if (popup && popup->isVisible()) {
                ok = capture(popup, QString::fromLatin1(page.id) + QStringLiteral("-popup") + suffix) && ok;
                popup->hide();
            } else {
                evidence << "Picker did not show " << page.id << suffix << '\n';
                ok = false;
            }
        }
    }
    theme.setMode(original);
    theme.setReduceMotion(originalMotion);
    if (ok)
        evidence << "Fluent Gallery UI smoke passed." << '\n';
    return ok;
}

} // namespace gallery
