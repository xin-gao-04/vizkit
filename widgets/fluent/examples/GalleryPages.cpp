#include "GalleryPages.h"
#include <vizkit/fluent/Fluent.h>

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QMenu>
#include <QVBoxLayout>

namespace gallery {
namespace {

using namespace vizkit::fluent;
using Id = FluentIcons::Id;
using C = FluentColor;
using Text = FluentTextStyle;
using Size = FluentSize;
using A = FluentButton::Appearance;
using Field = FluentFieldAppearance;
using Status = FluentStatus;
using Tone = FluentLabel::Tone;

const Size sizes[] = {Size::Small, Size::Medium, Size::Large};
const char* sizeNames[] = {"小", "中", "大"};

FluentLabel* copy(const QString& value, Text style = Text::Body1, Tone tone = Tone::Default)
{
    auto* label = new FluentLabel(value);
    label->setTextStyle(style);
    label->setTone(tone);
    label->setWordWrap(true);
    return label;
}

class SamplePanel final : public QWidget
{
public:
    SamplePanel() { new FluentControl(this); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& tokens = FluentTheme::instance().tokens();
        QPainter p(this);
        FluentStyleHelper::roundedRect(p, rect(), FluentTokens::radius(FluentRadius::XLarge),
                                       tokens.color(C::NeutralBackground1), tokens.color(C::NeutralStroke2));
    }
};

QVBoxLayout* panel(QVBoxLayout* page, const QString& heading, const QString& caption = QString())
{
    auto* widget = new SamplePanel;
    auto* body = new QVBoxLayout(widget);
    body->setContentsMargins(20, 16, 20, 20);
    body->setSpacing(12);
    body->addWidget(copy(heading, Text::Body1Strong));
    if (!caption.isEmpty())
        body->addWidget(copy(caption, Text::Caption1, Tone::Secondary));
    page->addWidget(widget);
    return body;
}

QHBoxLayout* row(QVBoxLayout* body)
{
    auto* line = new QHBoxLayout;
    line->setSpacing(8);
    body->addLayout(line);
    line->addStretch();
    return line;
}

void add(QHBoxLayout* line, QWidget* widget)
{
    line->insertWidget(line->count() - 1, widget, 0, Qt::AlignVCenter);
}

void icon(FluentButton* button, Id id)
{
    button->setIconName(FluentIcons::name(id));
}

void buttons(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("按钮外观"), QStringLiteral("主要操作用 Primary，不可撤销的操作用 Danger。"));
    const A variants[] = {A::Secondary, A::Primary, A::Outline, A::Subtle, A::Transparent, A::Danger};
    const char* names[] = {"Secondary", "Primary", "Outline", "Subtle", "Transparent", "Danger"};
    auto* styles = row(body);
    for (int i = 0; i < 6; ++i) {
        auto* button = new FluentButton(QString::fromLatin1(names[i]));
        button->setAppearance(variants[i]);
        add(styles, button);
    }
    auto* examples = panel(page, QStringLiteral("尺寸、形状和状态"), QStringLiteral("按 Tab 查看键盘焦点。"));
    auto* scale = row(examples);
    for (int i = 0; i < 3; ++i) {
        auto* button = new FluentButton(QString::fromUtf8(sizeNames[i]));
        button->setControlSize(sizes[i]);
        icon(button, Id::Add);
        add(scale, button);
    }
    auto* states = row(examples);
    auto* circle = new FluentButton;
    circle->setShape(FluentButton::Shape::Circular);
    circle->setAppearance(A::Primary);
    circle->setAccessibleName(QStringLiteral("添加示例"));
    icon(circle, Id::Add);
    add(states, circle);
    auto* square = new FluentButton;
    square->setShape(FluentButton::Shape::Square);
    square->setAccessibleName(QStringLiteral("查找示例"));
    icon(square, Id::Search);
    add(states, square);
    auto* loading = new FluentButton(QStringLiteral("加载中"));
    loading->setAppearance(A::Primary);
    loading->setLoading(true);
    add(states, loading);
    auto* disabled = new FluentButton(QStringLiteral("已禁用"));
    disabled->setEnabled(false);
    add(states, disabled);
}

void toggles(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("保持选中状态"), QStringLiteral("再次点击可取消选中。"));
    auto* scale = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* toggle = new FluentToggleButton(QString::fromUtf8(sizeNames[i]));
        toggle->setControlSize(sizes[i]);
        toggle->setChecked(i != 0);
        toggle->setAppearance(i == 2 ? A::Primary : A::Outline);
        icon(toggle, Id::Star);
        add(scale, toggle);
    }
    auto* disabled = new FluentToggleButton(QStringLiteral("已置顶"));
    disabled->setChecked(true);
    disabled->setEnabled(false);
    add(row(body), disabled);
}

void splitButtons(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("主操作和菜单"), QStringLiteral("点击箭头或按 Alt+↓ 打开菜单。"));
    auto* options = row(body);
    auto* result = copy(QStringLiteral("此处会显示你选择的操作。"), Text::Caption1, Tone::Secondary);
    for (int i = 0; i < 3; ++i) {
        auto* split = new FluentSplitButton(QString::fromUtf8(sizeNames[i]));
        split->setIconName(FluentIcons::name(Id::Add));
        split->setControlSize(sizes[i]);
        split->setAppearance(i == 1 ? A::Primary : A::Secondary);
        auto* menu = new FluentMenu(split);
        for (const auto* name : {"新建笔记", "新建文件夹"}) {
            auto* action = menu->addAction(QString::fromUtf8(name));
            QObject::connect(action, &QAction::triggered, result, [result, action] { result->setText(action->text()); });
        }
        split->setMenu(menu);
        QObject::connect(split, &FluentSplitButton::clicked, result, [result] { result->setText(QStringLiteral("新建草稿")); });
        add(options, split);
    }
    auto* disabled = new FluentSplitButton(QStringLiteral("已禁用"));
    disabled->setEnabled(false);
    add(row(body), disabled);
    body->addWidget(result);
}

void links(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("行内链接和独立链接"), QStringLiteral("激活链接后，由应用负责跳转。"));
    auto* line = row(body);
    auto* message = copy(QStringLiteral("尚未选择跳转目标。"), Text::Caption1, Tone::Secondary);
    for (int i = 0; i < 3; ++i) {
        auto* link = new FluentHyperlink(i == 1 ? QStringLiteral("现场笔记") : i == 2 ? QStringLiteral("路线图") : QStringLiteral("关于 Lumen"));
        link->setControlSize(sizes[i]);
        link->setAppearance(i == 0 ? FluentHyperlink::Appearance::Inline : FluentHyperlink::Appearance::Standalone);
        link->setUrl(QUrl(QStringLiteral("gallery:/sample/%1").arg(i + 1)));
        QObject::connect(link, &FluentHyperlink::activated, message, [message](const QUrl& url) {
            message->setText(QStringLiteral("已选择目标 %1").arg(url.path()));
        });
        add(line, link);
    }
    auto* disabled = new FluentHyperlink(QStringLiteral("不可用"));
    disabled->setEnabled(false);
    add(line, disabled);
    body->addWidget(message);
}

void checkBoxes(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("未选、部分选中和全选"), QStringLiteral("用部分选中状态表示一组选项中只有部分被选中。"));
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* check = new FluentCheckBox(QString::fromUtf8(sizeNames[i]));
        check->setControlSize(sizes[i]);
        check->setTristate(i == 1);
        check->setCheckState(static_cast<Qt::CheckState>(i));
        add(line, check);
    }
    auto* disabled = new FluentCheckBox(QStringLiteral("已禁用"));
    disabled->setChecked(true);
    disabled->setEnabled(false);
    add(row(body), disabled);
}

void radioButtons(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("单选"), QStringLiteral("按方向键切换组内选项。"));
    auto* group = new QButtonGroup(body->parentWidget());
    auto* line = row(body);
    const char* options[] = {"Cedar studio", "Hazel studio", "Willow studio", "不可用"};
    for (int i = 0; i < 4; ++i) {
        auto* choice = new FluentRadioButton(QString::fromUtf8(options[i]));
        choice->setControlSize(sizes[i % 3]);
        choice->setChecked(i == 0);
        choice->setEnabled(i != 3);
        group->addButton(choice);
        add(line, choice);
    }
}

void switches(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("即时生效的设置"), QStringLiteral("按空格键或点击文字切换开关。"));
    auto* line = row(body);
    const char* names[] = {"环境光", "自动保存", "免打扰时段", "由系统管理"};
    for (int i = 0; i < 4; ++i) {
        auto* toggle = new FluentSwitch(QString::fromUtf8(names[i]));
        toggle->setControlSize(sizes[i % 3]);
        toggle->setChecked(i % 2 != 0);
        toggle->setEnabled(i != 3);
        add(line, toggle);
    }
}

void sliders(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("方向和刻度"), QStringLiteral("拖动滑块查看当前值。按方向键可逐步调整。"));
    auto* line = row(body);
    for (int i = 0; i < 4; ++i) {
        auto* slider = new FluentSlider(i == 2 ? Qt::Vertical : Qt::Horizontal);
        slider->setAccessibleName(QString::fromUtf8(sizeNames[i % 3]) + QStringLiteral("尺寸滑块"));
        slider->setControlSize(sizes[i % 3]);
        slider->setRange(0, 100);
        slider->setValue(25 + i * 20);
        slider->setTickPosition(i == 0 ? QSlider::NoTicks : QSlider::TicksBothSides);
        slider->setTickInterval(20);
        slider->setEnabled(i != 3);
        if (i == 2)
            slider->setMinimumHeight(slider->sizeHint().height());
        add(line, slider);
    }
}

void textInputs(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("描边、下划线和填充"), QStringLiteral("将焦点移到输入框，查看底部的品牌色线条。"));
    auto* line = row(body);
    const char* hints[] = {"项目名称", "地点", "昵称"};
    const Field styles[] = {Field::Outline, Field::Underline, Field::Filled};
    for (int i = 0; i < 3; ++i) {
        auto* input = new FluentTextInput;
        input->setPlaceholderText(QString::fromUtf8(hints[i]));
        input->setAccessibleName(QString::fromUtf8(hints[i]));
        input->setControlSize(sizes[i]);
        input->setAppearance(styles[i]);
        input->setClearButtonEnabled(i != 0);
        add(line, input);
    }
    auto* states = panel(page, QStringLiteral("输入框装饰与校验"));
    auto* options = row(states);
    auto* units = new FluentTextInput("18");
    units->setContentBefore(copy("~", Text::Body1, Tone::Secondary));
    units->setContentAfter(copy("km", Text::Caption1, Tone::Secondary));
    units->setAccessibleName(QStringLiteral("路线距离（公里）"));
    units->setValidation(FluentValidation::Success);
    add(options, units);
    auto* error = new FluentTextInput(QStringLiteral("未收录的路线"));
    error->setAccessibleName(QStringLiteral("路线"));
    error->setAccessibleDescription(QStringLiteral("请选择已有路线"));
    error->setValidation(FluentValidation::Error);
    add(options, error);
    auto* disabled = new FluentTextInput(QStringLiteral("已禁用"));
    disabled->setAccessibleName(QStringLiteral("禁用的示例"));
    disabled->setEnabled(false);
    add(options, disabled);
}

void passwordBoxes(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("显示和隐藏密码"), QStringLiteral("点击眼睛图标，或按 Tab 聚焦后按空格键。"));
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* input = new FluentPasswordBox;
        input->setAccessibleName(QString::fromUtf8(sizeNames[i]) + QStringLiteral("尺寸密码框"));
        input->setControlSize(sizes[i]);
        input->setText("sample-pebble");
        input->setRevealed(i == 1);
        input->setEnabled(i != 2);
        add(line, input);
    }
}

void searchBoxes(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("提交搜索"), QStringLiteral("按 Enter 或点击搜索图标提交。清空后会重新显示占位提示。"));
    auto* line = row(body);
    auto* result = copy(QStringLiteral("尚未提交搜索。"), Text::Caption1, Tone::Secondary);
    for (int i = 0; i < 3; ++i) {
        auto* search = new FluentSearchBox;
        search->setControlSize(sizes[i]);
        search->setAccessibleName(QString::fromUtf8(sizeNames[i]) + QStringLiteral("尺寸搜索框"));
        search->setEnabled(i != 2);
        if (i == 1)
            search->setText("Lumen garden");
        QObject::connect(search, &FluentSearchBox::searchRequested, result, [result](const QString& query) {
            result->setText(query.isEmpty() ? QStringLiteral("搜索内容为空") : QStringLiteral("搜索「%1」").arg(query));
        });
        add(line, search);
    }
    body->addWidget(result);
}

void textAreas(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("多行编辑"), QStringLiteral("按 Tab 移到下一项，按 Enter 换行。"));
    const char* hints[] = {"现场笔记", "输入详细说明", "已禁用"};
    const Field styles[] = {Field::Outline, Field::Underline, Field::Filled};
    for (int i = 0; i < 3; ++i) {
        auto* area = new FluentTextArea;
        area->setControlSize(sizes[i]);
        area->setAppearance(styles[i]);
        area->setPlaceholderText(QString::fromUtf8(hints[i]));
        area->setAccessibleName(QString::fromUtf8(hints[i]));
        area->setEnabled(i != 2);
        if (i == 0)
            area->setPlainText(QStringLiteral("Lumen garden 在黄昏开放。\n请带上速写本和一盏小灯笼。"));
        if (i == 1)
            area->setValidation(FluentValidation::Warning);
        body->addWidget(area);
    }
}

template<typename Spin, typename Value>
void spinBoxes(QVBoxLayout* page, Value step)
{
    auto* body = panel(page, QStringLiteral("取值范围和精确输入"), QStringLiteral("可直接输入数值，也可用方向键或增减按钮调整。"));
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* spin = new Spin;
        spin->setRange(0, 30);
        spin->setValue(i == 0 ? 0 : i == 2 ? 30 : 12);
        spin->setSingleStep(step);
        spin->setSuffix(" km");
        spin->setControlSize(sizes[i]);
        spin->setAccessibleName(QString::fromUtf8(sizeNames[i]) + QStringLiteral("尺寸路线长度输入框"));
        spin->setButtonSymbols(i == 1 ? QAbstractSpinBox::PlusMinus : QAbstractSpinBox::UpDownArrows);
        spin->setEnabled(i != 2);
        add(line, spin);
    }
}

void progressBars(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("确定进度和不确定进度"), QStringLiteral("进度可量化时，用确定进度条显示完成比例。"));
    const Status states[] = {Status::Brand, Status::Success, Status::Warning};
    for (int i = 0; i < 3; ++i) {
        auto* progress = new FluentProgressBar;
        progress->setControlSize(sizes[i]);
        progress->setStatus(states[i]);
        progress->setValue(25 + 22 * i);
        progress->setTextVisible(true);
        progress->setAccessibleName(QStringLiteral("示例进度"));
        body->addWidget(progress);
    }
    auto* busy = new FluentProgressBar;
    busy->setAccessibleName(QStringLiteral("正在计算路线"));
    busy->setIndeterminate(true);
    body->addWidget(busy);
}

void rings(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("紧凑的进度指示"), QStringLiteral("进度环可以显示完成比例，也可以表示任务正在进行。"));
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* ring = new FluentProgressRing;
        ring->setControlSize(sizes[i]);
        ring->setValue(24 + i * 25);
        ring->setAccessibleName(QStringLiteral("路线准备进度"));
        ring->setTextVisible(i == 2);
        ring->setStatus(i == 1 ? Status::Success : Status::Brand);
        add(line, ring);
    }
}

void spinners(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("忙碌指示器"), QStringLiteral("开启「减少动画」后，指示器会保持可见并停止转动。"));
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* spinner = new FluentSpinner;
        spinner->setControlSize(sizes[i]);
        spinner->setAccessibleName(QStringLiteral("正在准备演示数据"));
        spinner->setEnabled(i != 2);
        add(line, spinner);
    }
    auto* reduce = new FluentSwitch(QStringLiteral("减少动画"));
    auto& theme = FluentTheme::instance();
    reduce->setChecked(theme.reduceMotion());
    QObject::connect(reduce, &FluentSwitch::toggled, &theme, &FluentTheme::setReduceMotion);
    QObject::connect(&theme, &FluentTheme::reduceMotionChanged, reduce, &FluentSwitch::setChecked);
    add(row(body), reduce);
}

void badges(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("状态、描边和强调样式"));
    const Status states[] = {Status::Neutral, Status::Brand, Status::Success, Status::Warning, Status::Danger, Status::Severe};
    const char* names[] = {"草稿", "排队中", "就绪", "已延迟", "失败", "待审核"};
    const Id icons[] = {Id::File, Id::Clock, Id::Success, Id::Warning, Id::Error, Id::Info};
    auto* line = row(body);
    for (int i = 0; i < 6; ++i) {
        auto* badge = new FluentBadge(QString::fromUtf8(names[i]));
        badge->setControlSize(sizes[i % 3]);
        badge->setStatus(states[i]);
        badge->setIconName(FluentIcons::name(icons[i]));
        badge->setShape(i % 2 ? FluentBadge::Shape::Pill : FluentBadge::Shape::Rounded);
        badge->setAppearance(i == 1 ? FluentBadge::Appearance::Filled : i == 3 ? FluentBadge::Appearance::Outline :
                             i == 5 ? FluentBadge::Appearance::Seamless : FluentBadge::Appearance::Tint);
        add(line, badge);
    }
}

void tags(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("已应用的筛选条件"), QStringLiteral("点击关闭按钮，或按 Tab 聚焦后用空格键移除标签。"));
    auto* line = row(body);
    auto* result = copy(QStringLiteral("移除一个标签，查看反馈。"), Text::Caption1, Tone::Secondary);
    const char* names[] = {"Cedar", "North trail", "傍晚"};
    const FluentTag::Appearance styles[] = {FluentTag::Appearance::Filled, FluentTag::Appearance::Outline, FluentTag::Appearance::Brand};
    for (int i = 0; i < 3; ++i) {
        auto* tag = new FluentTag(QString::fromUtf8(names[i]));
        tag->setAppearance(styles[i]);
        tag->setControlSize(sizes[i]);
        tag->setDismissable(i != 0);
        tag->setIconName(FluentIcons::name(i == 2 ? Id::Moon : Id::Star));
        QObject::connect(tag, &FluentTag::dismissed, result, [result, tag] {
            result->setText(QStringLiteral("已移除「%1」").arg(tag->text()));
            tag->hide();
        });
        add(line, tag);
    }
    auto* reset = new FluentButton(QStringLiteral("恢复标签"));
    reset->setAppearance(A::Subtle);
    QObject::connect(reset, &FluentButton::clicked, body->parentWidget(), [line, result] {
        for (int i = 0; i < line->count() - 1; ++i)
            line->itemAt(i)->widget()->show();
        result->setText(QStringLiteral("标签已恢复。"));
    });
    add(row(body), reset);
    body->addWidget(result);
}

void avatars(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("姓名首字母、图标和图片"), QStringLiteral("在线状态标记为示例头像补充状态信息。"));
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* avatar = new FluentAvatar;
        avatar->setControlSize(sizes[i]);
        if (i == 0)
            avatar->setInitials("AL");
        avatar->setShape(i == 1 ? FluentAvatar::Shape::Square : FluentAvatar::Shape::Circular);
        avatar->setPresence(i == 0 ? FluentAvatar::Presence::Available : i == 1 ? FluentAvatar::Presence::Away :
                            FluentAvatar::Presence::Busy);
        avatar->setAccessibleName(i == 0 ? QStringLiteral("Ari Linden，在线") : i == 1 ? QStringLiteral("访客，离开") : QStringLiteral("Rowan Vale，忙碌"));
        if (i == 2) {
            QPixmap image(80, 80);
            QPainter p(&image);
            QLinearGradient gradient(0, 0, 80, 80);
            gradient.setColorAt(0, QColor("#e29671"));
            gradient.setColorAt(1, QColor("#644e87"));
            p.fillRect(image.rect(), gradient);
            FluentIcons::paint(p, QRectF(15, 15, 50, 50), Id::User, Qt::white);
            p.end();
            avatar->setImage(image);
        }
        add(line, avatar);
    }
}

void dividers(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("划分内容"));
    body->addWidget(copy(QStringLiteral("晨间路线")));
    body->addWidget(new FluentDivider);
    auto* labeled = new FluentDivider;
    labeled->setText(QStringLiteral("计划活动"));
    body->addWidget(labeled);
    auto* columns = row(body);
    add(columns, copy(QStringLiteral("出发")));
    auto* vertical = new FluentDivider;
    vertical->setOrientation(Qt::Vertical);
    vertical->setMinimumHeight(36);
    add(columns, vertical);
    add(columns, copy(QStringLiteral("到达")));
}

void labels(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("文本语气和字号"), QStringLiteral("按 Alt+L 聚焦「地点」输入框。"));
    const char* names[] = {"Default", "Secondary", "Muted", "Brand"};
    for (int i = 0; i < 4; ++i)
        body->addWidget(copy(QString::fromLatin1(names[i]), Text::Body1, static_cast<Tone>(i)));
    auto* input = new FluentTextInput;
    input->setAccessibleName(QStringLiteral("地点"));
    auto* buddy = copy(QStringLiteral("地点(&L)"), Text::Body1Strong);
    buddy->setBuddy(input);
    body->addWidget(buddy);
    add(row(body), input);
}

void toolTips(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("悬停或聚焦"), QStringLiteral("将指针停在按钮上，或按 Tab 聚焦按钮。按 Esc 关闭提示。"));
    auto* line = row(body);
    auto* button = new FluentButton(QStringLiteral("路线详情"));
    icon(button, Id::Info);
    auto* tip = new FluentToolTip(button, QStringLiteral("穿过 Lumen garden 的示例路线"));
    QObject::connect(button, &QPushButton::clicked, tip, &FluentToolTip::showNow);
    button->setObjectName(QStringLiteral("gallery-surface-trigger"));
    button->findChild<FluentPopupSurface*>()->setObjectName(QStringLiteral("gallery-surface-capture"));
    add(line, button);
    auto* favorite = new FluentButton;
    favorite->setAccessibleName(QStringLiteral("收藏"));
    favorite->setAppearance(A::Outline);
    icon(favorite, Id::Star);
    new FluentToolTip(favorite, QStringLiteral("将这条路线加入收藏"));
    add(line, favorite);
}

class Swatch final : public QWidget
{
public:
    Swatch(const QString& name, std::function<QColor(const FluentTokens&)> value)
        : name_(name), value_(std::move(value))
    {
        new FluentControl(this);
        setAccessibleName(name);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return QSize(136, 58); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& tokens = FluentTheme::instance().tokens();
        const QColor sample = value_(tokens);
        QPainter p(this);
        p.setPen(tokens.color(C::NeutralForeground1));
        p.setFont(FluentTokens::font(Text::Caption1));
        p.drawText(QRect(0, 0, width(), 19), Qt::AlignLeft | Qt::AlignVCenter,
                   FluentStyleHelper::elide(p.fontMetrics(), name_, width()));
        const QRectF well(0, 20, width(), 28);
        const int radius = FluentTokens::radius(FluentRadius::Medium);
        const auto fill = FluentStyleHelper::stateLayer(tokens.color(C::NeutralBackground1), sample);
        FluentStyleHelper::roundedRect(p, well, radius, fill, tokens.color(C::NeutralStroke2));
        p.setPen(FluentTokens::contrastingForeground(fill));
        p.drawText(well, Qt::AlignCenter, sample.name(sample.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb).toUpper());
    }

private:
    QString name_;
    std::function<QColor(const FluentTokens&)> value_;
};

void colors(QVBoxLayout* page)
{
    auto* ramps = panel(page, QStringLiteral("中性色和品牌色阶"));
    auto* steps = new QGridLayout;
    ramps->addLayout(steps);
    for (int i = 0; i <= 10; ++i) {
        const int level = i * 10;
        steps->addWidget(new Swatch(QStringLiteral("Neutral %1").arg(level),
                         [level](const FluentTokens& tokens) { return tokens.neutral(level); }), i / 6, i % 6);
    }
    for (int i = 0; i < 16; ++i) {
        const int step = (i + 1) * 10;
        steps->addWidget(new Swatch(QStringLiteral("Brand %1").arg(step),
                         [step](const FluentTokens& tokens) { return tokens.brand(step); }), i / 6 + 2, i % 6);
    }
    auto* aliases = new QGridLayout;
    aliases->setHorizontalSpacing(14);
    panel(page, QStringLiteral("语义颜色别名"))->addLayout(aliases);
    for (int i = 0; i < static_cast<int>(C::Count); ++i) {
        const auto token = static_cast<C>(i);
        auto* swatch = new Swatch(QString::fromLatin1(FluentTokens::colorName(token)),
                                  [token](const FluentTokens& tokens) { return tokens.color(token); });
        aliases->addWidget(swatch, i / 4, i % 4);
    }
}

void typography(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("字体层级"), QStringLiteral("使用 Segoe UI Variable、Segoe UI 或系统字体。"));
    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    body->addLayout(grid);
    const char* names[] = {"Caption 2", "Caption 1", "Body 1", "Body 1 strong", "Body 2",
                           "Subtitle 2", "Subtitle 1", "Title 3", "Title 2", "Title 1"};
    for (int i = 0; i < 10; ++i) {
        const auto style = static_cast<Text>(i);
        const auto metrics = FluentTokens::typography(style);
        const auto details = QStringLiteral("%1  %2/%3").arg(QString::fromLatin1(names[i]))
                             .arg(metrics.pixels).arg(metrics.lineHeight);
        grid->addWidget(copy(details, Text::Caption1, Tone::Muted), i, 0);
        grid->addWidget(copy(QStringLiteral("漫步 Lumen garden"), style), i, 1);
    }
}

void icons(QVBoxLayout* page)
{
    auto* body = panel(page, QStringLiteral("绘制的图标"));
    auto* grid = new QGridLayout;
    body->addLayout(grid);
    const auto names = FluentIcons::names();
    for (int i = 0; i < names.size(); ++i) {
        auto* tile = new FluentBadge(names.at(i));
        tile->setIconName(names.at(i));
        tile->setAppearance(FluentBadge::Appearance::Outline);
        tile->setShape(FluentBadge::Shape::Rounded);
        tile->setControlSize(Size::Small);
        grid->addWidget(tile, i / 4, i % 4);
    }
}

} // namespace

QVBoxLayout* samplePanel(QVBoxLayout* page, const QString& heading, const QString& caption)
{
    return panel(page, heading, caption);
}

const QVector<Category>& categories()
{
    static const QVector<Category> result = {
        {"Basic Input", Id::Add}, {"Selection", Id::Check}, {"Text", Id::Text},
        {"Collections", Id::Grid}, {"Charts", Id::Chart}, {"Navigation", Id::ArrowRight}, {"Menus & Toolbars", Id::More},
        {"Dialogs & Flyouts", Id::Folder}, {"Status & Info", Id::Info}, {"Layout", Id::File},
        {"Foundation", Id::Palette}
    };
    return result;
}

const QVector<GalleryPage>& pages()
{
    static const QVector<GalleryPage> registry = QVector<GalleryPage>{
        {"button", "Basic Input", "Button", "触发一项操作。", Id::Add, buttons},
        {"toggle-button", "Basic Input", "ToggleButton", "切换并保持选中状态。", Id::Star, toggles},
        {"split-button", "Basic Input", "SplitButton", "将主操作与简短菜单放在同一个控件中。", Id::ChevronDown, splitButtons},
        {"slider", "Basic Input", "Slider", "在指定范围内调整数值。", Id::Remove, sliders},
        {"spinbox", "Basic Input", "SpinBox", "按步长调整整数。", Id::ChevronUp,
            [](QVBoxLayout* page) { spinBoxes<FluentSpinBox>(page, 1); }},
        {"numberbox", "Basic Input", "DoubleSpinBox / NumberBox", "按步长调整小数。", Id::ChevronUp,
            [](QVBoxLayout* page) { spinBoxes<FluentDoubleSpinBox>(page, 0.25); }},
        {"unit-inputs", "Basic Input", "单位输入与范围滑块", "输入带单位的数值，或移动两个手柄来选择范围。", Id::Settings, unitInputs, "unit inputs FluentUnitSpinBox FluentRangeSlider"},
        {"checkbox", "Selection", "CheckBox", "选择一个或多个选项。", Id::Check, checkBoxes},
        {"radio-button", "Selection", "RadioButton", "从一组中选择一项。", Id::Success, radioButtons},
        {"switch", "Selection", "Switch", "开启或关闭一项设置。", Id::Settings, switches},
        {"tag", "Selection", "Tag / Token", "用标签表示可移除的选项。", Id::Close, tags},
        {"combo-box", "Selection", "ComboBox / Dropdown", "从分组列表中选择，并查看选项的补充说明。", Id::ChevronDown, comboBoxes},
        {"auto-complete", "Selection", "AutoComplete", "随输入筛选选项，并将选择添加为可移除的标签。", Id::Search, autoCompletes, "ComboboxEdit"},
        {"text-input", "Text", "TextInput", "输入一行文本。", Id::Text, textInputs},
        {"password-box", "Text", "PasswordBox", "隐藏或显示密码。", Id::EyeOff, passwordBoxes},
        {"search-box", "Text", "SearchBox", "输入并提交搜索。", Id::Search, searchBoxes},
        {"text-area", "Text", "TextArea", "编辑多行文本。", Id::File, textAreas},
        {"label", "Text", "Label", "为文本应用不同的字体层级。", Id::Text, labels},
        {"dock-layout", "Layout", "停靠布局", "拖动、分组或浮动工作面板，并保存布局以便稍后恢复。", Id::NavigationPane, dockLayouts, "FluentDockManager"},
        {"window-chrome", "Layout", "窗口标题栏与状态栏", "在独立窗口中体验自定义标题栏、窗口贴靠和状态反馈。", Id::Monitor, windowChrome, "FluentTitleBar FluentStatusBar FluentFramelessWindow"},
        {"tree-view", "Collections", "TreeView", "浏览多级文件夹，按需加载分支。", Id::Folder, treeViews},
        {"data-grid", "Collections", "DataGrid", "在数据模型驱动的表格中排序、调整列宽和选择行。", Id::Grid, dataGrids, "DataTable"},
        {"property-grid", "Collections", "属性面板", "按类别浏览和编辑属性，也可以同时修改两个对象的共有属性。", Id::Settings, propertyGrids, "FluentPropertyGrid"},
        {"log-console", "Collections", "日志控制台", "查看实时日志，按级别筛选并在匹配结果之间跳转。", Id::File, logConsole, "FluentLogConsole regex"},
        {"list-view", "Collections", "ListView", "在列表中选择带头像和补充文字的数据项。", Id::User, listViews},
        {"hyperlink", "Navigation", "Hyperlink", "跳转到指定位置。", Id::Link, links},
        {"pagination", "Navigation", "Pagination", "翻页浏览数据模型中的内容。", Id::ArrowRight, pagination, "PagingProxyModel"},
        {"tooltip", "Dialogs & Flyouts", "Tooltip", "在控件旁显示简短说明。", Id::Info, toolTips},
        {"progress-bar", "Status & Info", "ProgressBar", "显示任务的推进情况。", Id::Remove, progressBars},
        {"progress-ring", "Status & Info", "ProgressRing", "以圆环显示进度。", Id::Clock, rings},
        {"spinner", "Status & Info", "Spinner", "指示耗时未知的任务仍在进行。", Id::Settings, spinners},
        {"badge", "Status & Info", "Badge", "显示简短的状态。", Id::Success, badges},
        {"avatar", "Status & Info", "Avatar", "用头像表示示例人物。", Id::User, avatars},
        {"empty-state", "Status & Info", "EmptyState", "说明列表为空的原因，并提供可执行的操作。", Id::Folder, emptyStates},
        {"skeleton", "Status & Info", "Skeleton", "加载时用占位形状预览内容布局。", Id::Grid, skeletons},
        {"divider", "Layout", "Divider", "Separate related content groups.", Id::Remove, dividers},
        {"colors", "Foundation", "Colors", "Inspect ramps and semantic aliases.", Id::Palette, colors},
        {"typography", "Foundation", "Typography", "View styles and line heights.", Id::Text, typography},
        {"icons", "Foundation", "Icons", "Browse the built-in icon set.", Id::Grid, icons}
    } + desktopPages() + chartPages();
    return registry;
}

} // namespace gallery
