#include <vizkit/fluent/FluentTokens.h>

#include <QApplication>
#include <QFontDatabase>
#include <QPalette>
#include <algorithm>
#include <cmath>

namespace vizkit { namespace fluent {
namespace {

struct ColorAlias
{
    const char* name;
    const char* light;
    const char* dark;
};

constexpr ColorAlias aliases[] = {
    {"NeutralForeground1", "#242424", "#FFFFFF"},
    {"NeutralForeground2", "#424242", "#D6D6D6"},
    {"NeutralForeground3", "#616161", "#ADADAD"},
    {"NeutralForegroundDisabled", "#8A8A8A", "#696969"},
    {"NeutralForegroundOnBrand", "#FFFFFF", "#FFFFFF"},
    {"NeutralBackground1", "#FFFFFF", "#292929"},
    {"NeutralBackground1Hover", "#F5F5F5", "#3D3D3D"},
    {"NeutralBackground1Pressed", "#E0E0E0", "#1F1F1F"},
    {"NeutralBackground1Selected", "#EBEBEB", "#383838"},
    {"NeutralBackground2", "#FAFAFA", "#1F1F1F"},
    {"NeutralBackground2Hover", "#F0F0F0", "#333333"},
    {"NeutralBackground2Pressed", "#DBDBDB", "#171717"},
    {"NeutralBackground2Selected", "#E5E5E5", "#2E2E2E"},
    {"NeutralBackground3", "#F5F5F5", "#141414"},
    {"NeutralBackground3Hover", "#EBEBEB", "#292929"},
    {"NeutralBackground3Pressed", "#D6D6D6", "#0F0F0F"},
    {"NeutralBackground3Selected", "#E0E0E0", "#242424"},
    {"NeutralBackground4", "#F0F0F0", "#0A0A0A"},
    {"NeutralBackground4Hover", "#FAFAFA", "#1A1A1A"},
    {"NeutralBackground4Pressed", "#D6D6D6", "#050505"},
    {"NeutralBackground4Selected", "#E0E0E0", "#141414"},
    {"NeutralBackground5", "#EBEBEB", "#050505"},
    {"NeutralBackground5Hover", "#F5F5F5", "#171717"},
    {"NeutralBackground5Pressed", "#D1D1D1", "#000000"},
    {"NeutralBackground5Selected", "#DBDBDB", "#0F0F0F"},
    {"NeutralBackground6", "#E6E6E6", "#000000"},
    {"NeutralBackground6Hover", "#F0F0F0", "#141414"},
    {"NeutralBackground6Pressed", "#CCCCCC", "#000000"},
    {"NeutralBackground6Selected", "#D6D6D6", "#0A0A0A"},
    {"NeutralBackgroundDisabled", "#F0F0F0", "#2B2B2B"},
    {"NeutralStroke1", "#D1D1D1", "#666666"},
    {"NeutralStroke2", "#E0E0E0", "#525252"},
    {"NeutralStrokeAccessible", "#616161", "#ADADAD"},
    {"NeutralStrokeDisabled", "#E0E0E0", "#424242"},
    {"SubtleBackground", "transparent", "transparent"},
    {"SubtleBackgroundHover", "#10000000", "#15FFFFFF"},
    {"SubtleBackgroundPressed", "#1D000000", "#24FFFFFF"},
    {"SubtleBackgroundSelected", "#15000000", "#1BFFFFFF"},
    {"BrandBackground", "@80", "@70"},
    {"BrandBackgroundHover", "@70", "@80"},
    {"BrandBackgroundPressed", "@60", "@60"},
    {"BrandBackgroundSelected", "@70", "@80"},
    {"BrandForeground1", "@80", "@110"},
    {"BrandForegroundLink", "@70", "@120"},
    {"BrandForegroundLinkHover", "@60", "@130"},
    {"BrandForegroundLinkPressed", "@50", "@110"},
    {"BrandStroke1", "@80", "@100"},
    {"BrandSubtleBackground", "@160", "@20"},
    {"BrandSubtleBackgroundHover", "@150", "@30"},
    {"CompoundBrandForeground1", "@80", "@110"},
    {"CompoundBrandBackground", "@80", "@100"},
    {"CompoundBrandBackgroundHover", "@70", "@110"},
    {"CompoundBrandBackgroundPressed", "@60", "@90"},
    {"CompoundBrandStroke", "@80", "@110"},
    {"DangerForeground", "#B10E1C", "#FF99A4"},
    {"DangerBackground", "#FDF3F4", "#3B1519"},
    {"DangerStroke", "#EEACB2", "#B10E1C"},
    {"DangerFill", "#C50F1F", "#A80F1E"},
    {"SuccessForeground", "#0E700E", "#9AD89A"},
    {"SuccessBackground", "#EEF8EE", "#0C3210"},
    {"SuccessStroke", "#9FD89F", "#287D2C"},
    {"WarningForeground", "#805500", "#FFE293"},
    {"WarningBackground", "#FFF9E5", "#3B2E0B"},
    {"WarningStroke", "#E5C365", "#997000"},
    {"SevereForeground", "#9B4100", "#FDBB91"},
    {"SevereBackground", "#FDF4EC", "#462607"},
    {"SevereStroke", "#F4C09D", "#A44B10"},
    {"FocusStrokeOuter", "#242424", "#FFFFFF"},
    {"FocusStrokeInner", "#FFFFFF", "#141414"},
    {"ShadowAmbient", "#18000000", "#45000000"},
    {"ShadowKey", "#30000000", "#80000000"},
    {"OverlayScrim", "#52000000", "#99000000"},
    {"DangerFillHover", "#B10E1C", "#C50F1F"},
    {"DangerFillPressed", "#960B18", "#920C1A"},
    {"DangerFillSelected", "#B10E1C", "#B10E1C"},
    {"ChartGridStroke", "#E0E0E0", "#525252"},
    {"ChartAxisForeground", "#616161", "#ADADAD"},
    {"ChartCrosshair", "#616161", "#ADADAD"},
    {"ChartTooltipBackground", "#FFFFFF", "#292929"},
};
static_assert(sizeof(aliases) / sizeof(aliases[0]) == static_cast<int>(FluentColor::Count),
              "Every color token requires an alias.");

constexpr QRgb defaultBrand[] = {
    0x061724, 0x082338, 0x0a2e4a, 0x0c3b5e, 0x0e4775, 0x0f548c, 0x115ea3, 0x0f6cbd,
    0x2886d3, 0x479ef5, 0x62abf5, 0x77b7f7, 0x96c6fa, 0xb4d6fa, 0xcfe4fa, 0xe9f3fc
};

QColor interpolate(const QColor& from, const QColor& to, qreal fraction)
{
    return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * fraction,
                            from.greenF() + (to.greenF() - from.greenF()) * fraction,
                            from.blueF() + (to.blueF() - from.blueF()) * fraction);
}

qreal luminance(const QColor& color)
{
    const auto linear = [](qreal component) {
        return component <= 0.04045 ? component / 12.92
                                    : std::pow((component + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
           0.0722 * linear(color.blueF());
}

} // namespace

FluentTokens::FluentTokens(bool dark, const QColor& accent) : dark_(dark)
{
    if (!accent.isValid() || accent.rgb() == (0xff000000u | defaultBrand[7])) {
        for (size_t i = 0; i < brand_.size(); ++i)
            brand_[i] = QColor::fromRgb(defaultBrand[i]);
        return;
    }
    QColor base = QColor::fromRgb(accent.rgb());
    while (luminance(base) > 0.18)
        base = interpolate(base, Qt::black, 0.08);
    while (luminance(base) < 0.09)
        base = interpolate(base, Qt::white, 0.08);

    for (int i = 0; i < 8; ++i)
        brand_[i] = interpolate(base, Qt::black, (7 - i) * 0.11);
    for (int i = 8; i < 16; ++i)
        brand_[i] = interpolate(base, Qt::white, (i - 7) * 0.11);
}

QColor FluentTokens::color(FluentColor token) const
{
    const auto index = static_cast<unsigned>(token);
    if (index >= static_cast<unsigned>(FluentColor::Count))
        return QColor();
    const char* value = dark_ ? aliases[index].dark : aliases[index].light;
    if (*value == '@')
        return brand(QByteArray(value + 1).toInt());
    return QColor(QString::fromLatin1(value));
}

const char* FluentTokens::colorName(FluentColor token)
{
    const auto index = static_cast<unsigned>(token);
    return index < static_cast<unsigned>(FluentColor::Count) ? aliases[index].name : "";
}

QColor FluentTokens::neutral(int level) const
{
    const int channel = qRound(qBound(0, level, 100) * 2.55);
    return QColor(channel, channel, channel);
}

QColor FluentTokens::brand(int step) const
{
    return brand_[qBound(1, step / 10, 16) - 1];
}

QColor FluentTokens::contrastingForeground(const QColor& opaqueBackground)
{
    const qreal level = luminance(opaqueBackground) + 0.05;
    return level / 0.05 >= 1.05 / level ? Qt::black : Qt::white;
}

QColor FluentTokens::chartColor(int index) const
{
    // Fluent UI data visualization hues, with separate tones for the two surfaces.
    constexpr QRgb light[] = {0xc45012, 0x008578, 0x8764b8, 0xab2778, 0x577b11, 0x986f0b, 0x4867cb};
    constexpr QRgb dark[] = {0xffa361, 0x4ad7c7, 0xc6a5ed, 0xf28ac3, 0xa7ce57, 0xf0c146, 0xa5a9ff};
    index = qMax(0, index) % chartPaletteSize();
    if (index == 0)
        return brand(dark_ ? 110 : 80);
    return QColor::fromRgb(dark_ ? dark[index - 1] : light[index - 1]);
}

qreal FluentTokens::chartFillOpacity() { return 0.18; }

QPalette FluentTokens::widgetPalette() const
{
    using C = FluentColor;
    QPalette palette;
    palette.setColor(QPalette::Window, color(C::NeutralBackground2));
    palette.setColor(QPalette::Base, color(C::NeutralBackground1));
    palette.setColor(QPalette::Button, color(C::NeutralBackground1));
    palette.setColor(QPalette::AlternateBase, color(C::NeutralBackground3));
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(role, color(C::NeutralForeground1));
        palette.setColor(QPalette::Disabled, role, color(C::NeutralForegroundDisabled));
    }
    palette.setColor(QPalette::PlaceholderText, color(C::NeutralForeground3));
    palette.setColor(QPalette::Disabled, QPalette::PlaceholderText, color(C::NeutralForegroundDisabled));
    palette.setColor(QPalette::Highlight, color(C::BrandBackground));
    palette.setColor(QPalette::HighlightedText, color(C::NeutralForegroundOnBrand));
    palette.setColor(QPalette::Link, color(C::BrandForegroundLink));
    return palette;
}

FluentTypography FluentTokens::typography(FluentTextStyle style)
{
    static const FluentTypography ramp[] = {
        {10, 14, QFont::Normal}, {12, 16, QFont::Normal}, {14, 20, QFont::Normal},
        {14, 20, QFont::DemiBold}, {16, 22, QFont::Normal}, {16, 22, QFont::DemiBold},
        {20, 28, QFont::DemiBold}, {24, 32, QFont::DemiBold}, {28, 36, QFont::DemiBold},
        {32, 40, QFont::DemiBold}
    };
    return ramp[static_cast<int>(style)];
}

QFont FluentTokens::font(FluentTextStyle style)
{
    static const QString family = [] {
        const QStringList families = QFontDatabase().families();
        for (const auto& candidate : {QStringLiteral("Segoe UI Variable"),
                                       QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI")}) {
            if (families.contains(candidate))
                return candidate;
        }
        return QApplication::font().family();
    }();
    const auto type = typography(style);
    QFont font(family);
    font.setPixelSize(type.pixels);
    font.setWeight(type.weight);
    return font;
}

int FluentTokens::radius(FluentRadius value)
{
    constexpr int radii[] = {0, 2, 4, 6, 8, 999};
    return radii[static_cast<int>(value)];
}

int FluentTokens::space(FluentSpace value)
{
    constexpr int spaces[] = {0, 2, 4, 6, 8, 10, 12, 16, 20, 24, 32};
    return spaces[static_cast<int>(value)];
}

QEasingCurve FluentTokens::curve(FluentCurve value)
{
    switch (value) {
    case FluentCurve::Standard: return QEasingCurve::InOutCubic;
    case FluentCurve::Decelerate: return QEasingCurve::OutCubic;
    case FluentCurve::Accelerate: return QEasingCurve::InCubic;
    case FluentCurve::Linear: return QEasingCurve::Linear;
    }
    return QEasingCurve::Linear;
}

int FluentTokens::controlHeight(FluentSize size)
{
    constexpr int heights[] = {24, 32, 40};
    return heights[static_cast<int>(size)];
}

int FluentTokens::iconSize(FluentSize size)
{
    constexpr int sizes[] = {12, 16, 20};
    return sizes[static_cast<int>(size)];
}

int FluentTokens::indicatorSize(FluentSize size)
{
    constexpr int sizes[] = {14, 18, 22};
    return sizes[static_cast<int>(size)];
}

int FluentTokens::minimumFieldWidth() { return 112; }
int FluentTokens::sliderLength() { return 144; }

int FluentTokens::progressThickness(FluentSize size)
{
    constexpr int widths[] = {2, 4, 6};
    return widths[static_cast<int>(size)];
}

int FluentTokens::busyCycleDuration() { return 1200; }

}} // namespace vizkit::fluent
