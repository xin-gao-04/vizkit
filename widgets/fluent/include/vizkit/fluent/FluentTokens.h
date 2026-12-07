#pragma once

#include <QColor>
#include <QEasingCurve>
#include <QFont>
#include <QObject>
#include <QPalette>
#include <array>

namespace vizkit { namespace fluent {

enum class FluentSize { Small, Medium, Large };
Q_NAMESPACE
Q_ENUM_NS(FluentSize)
enum class FluentTextStyle { Caption2, Caption1, Body1, Body1Strong, Body2, Subtitle2, Subtitle1, Title3, Title2, Title1 };
Q_ENUM_NS(FluentTextStyle)
enum class FluentRadius { None, Small, Medium, Large, XLarge, Circular };
enum class FluentSpace { None, Xxs, Xs, S, Sn, Mn, M, L, Xl, Xxl, Xxxl };
enum class FluentElevation { Level2 = 2, Level4 = 4, Level8 = 8, Level16 = 16 };
enum class FluentMotion { UltraFast = 50, Faster = 100, Fast = 150, Normal = 200, Slow = 250, Slower = 300 };
enum class FluentCurve { Standard, Decelerate, Accelerate, Linear };
enum class FluentStroke { Thin = 1, Thick = 2, Thicker = 3 };
enum class FluentValidation { None, Success, Warning, Error };
Q_ENUM_NS(FluentValidation)
enum class FluentFieldAppearance { Outline, Underline, Filled };
Q_ENUM_NS(FluentFieldAppearance)
enum class FluentStatus { Neutral, Brand, Success, Warning, Danger, Severe };
Q_ENUM_NS(FluentStatus)

enum class FluentColor {
    NeutralForeground1,
    NeutralForeground2,
    NeutralForeground3,
    NeutralForegroundDisabled,
    NeutralForegroundOnBrand,
    NeutralBackground1,
    NeutralBackground1Hover,
    NeutralBackground1Pressed,
    NeutralBackground1Selected,
    NeutralBackground2,
    NeutralBackground2Hover,
    NeutralBackground2Pressed,
    NeutralBackground2Selected,
    NeutralBackground3,
    NeutralBackground3Hover,
    NeutralBackground3Pressed,
    NeutralBackground3Selected,
    NeutralBackground4,
    NeutralBackground4Hover,
    NeutralBackground4Pressed,
    NeutralBackground4Selected,
    NeutralBackground5,
    NeutralBackground5Hover,
    NeutralBackground5Pressed,
    NeutralBackground5Selected,
    NeutralBackground6,
    NeutralBackground6Hover,
    NeutralBackground6Pressed,
    NeutralBackground6Selected,
    NeutralBackgroundDisabled,
    NeutralStroke1,
    NeutralStroke2,
    NeutralStrokeAccessible,
    NeutralStrokeDisabled,
    SubtleBackground,
    SubtleBackgroundHover,
    SubtleBackgroundPressed,
    SubtleBackgroundSelected,
    BrandBackground,
    BrandBackgroundHover,
    BrandBackgroundPressed,
    BrandBackgroundSelected,
    BrandForeground1,
    BrandForegroundLink,
    BrandForegroundLinkHover,
    BrandForegroundLinkPressed,
    BrandStroke1,
    BrandSubtleBackground,
    BrandSubtleBackgroundHover,
    CompoundBrandForeground1,
    CompoundBrandBackground,
    CompoundBrandBackgroundHover,
    CompoundBrandBackgroundPressed,
    CompoundBrandStroke,
    DangerForeground,
    DangerBackground,
    DangerStroke,
    DangerFill,
    SuccessForeground,
    SuccessBackground,
    SuccessStroke,
    WarningForeground,
    WarningBackground,
    WarningStroke,
    SevereForeground,
    SevereBackground,
    SevereStroke,
    FocusStrokeOuter,
    FocusStrokeInner,
    ShadowAmbient,
    ShadowKey,
    OverlayScrim,
    DangerFillHover,
    DangerFillPressed,
    DangerFillSelected,
    ChartGridStroke,
    ChartAxisForeground,
    ChartCrosshair,
    ChartTooltipBackground,
    Count
};

struct FluentTypography
{
    int pixels;
    int lineHeight;
    QFont::Weight weight;
};

class FluentTokens
{
public:
    explicit FluentTokens(bool dark = false, const QColor& accent = QColor());

    bool isDark() const { return dark_; }
    QColor color(FluentColor token) const;
    static const char* colorName(FluentColor token);
    QColor neutral(int level) const;
    QColor brand(int step) const;
    static QColor contrastingForeground(const QColor& opaqueBackground);
    static constexpr int chartPaletteSize() { return 8; }
    QColor chartColor(int index) const;
    static qreal chartFillOpacity();
    QPalette widgetPalette() const;

    static FluentTypography typography(FluentTextStyle style);
    static QFont font(FluentTextStyle style = FluentTextStyle::Body1);
    static int radius(FluentRadius value);
    static int space(FluentSpace value);
    static int stroke(FluentStroke value) { return static_cast<int>(value); }
    static int elevation(FluentElevation value) { return static_cast<int>(value); }
    static int duration(FluentMotion value) { return static_cast<int>(value); }
    static QEasingCurve curve(FluentCurve value);
    static int controlHeight(FluentSize size);
    static int iconSize(FluentSize size);
    static int indicatorSize(FluentSize size);
    static int minimumFieldWidth();
    static int sliderLength();
    static int progressThickness(FluentSize size);
    static int busyCycleDuration();

private:
    bool dark_;
    std::array<QColor, 16> brand_;
};

}} // namespace vizkit::fluent
