# Embed Fluent controls

Link `vizkit::fluent` to a Qt 5.12 Widgets application and include
`<vizkit/fluent/Fluent.h>` or the individual control headers. Create widgets
and call the theme manager on the GUI thread.

```cpp
#include <vizkit/fluent/Fluent.h>

using namespace vizkit::fluent;

FluentTheme::instance().setMode(FluentTheme::Mode::System);
auto* button = new FluentButton(QStringLiteral("Create note"), parent);
button->setAppearance(FluentButton::Appearance::Primary);
button->setIconName(FluentIcons::name(FluentIcons::Id::Add));
layout->addWidget(button);
```

Use `setAccessibleName()` for icon-only actions and inputs without a buddy
label. The host can use `FluentTheme::instance().tokens().widgetPalette()` for
its own Qt Widgets and apply it again on `themeChanged()`.

Run `VizKitFluentGallery` to explore the current controls. Use
`VizKitFluentGallery --smoke <directory>` to capture the registry in light and
dark offscreen. See the [Fluent guide](../../docs/fluent.md) for API conventions,
test targets, popup and content ownership, and keyboard behavior.

Attach a `FluentChartModel` to Line, Area, Bar, Scatter or Pie, or adapt a Qt
item model with `FluentChartModelAdapter`. Feed Realtime with
`append(index, timeMs, value)`. Embed a Sparkline in a layout or install
`FluentSparklineDelegate` on a DataGrid column. See the
[Charts guide](../../docs/fluent.md#charts) for the input format and examples.
