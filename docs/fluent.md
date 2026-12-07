# VizKit Fluent

VizKit Fluent is a statically linked C++14 library for Qt 5.12 Widgets. It
uses Fluent 2 design principles and Windows desktop controls as references.
The library draws its own surfaces and icons. The Gallery uses fictional examples.
[Fluent 2 Design System](https://fluent2.microsoft.design/)

![VizKit Fluent Gallery home in dark mode](assets/fluent-gallery-dark.png)

[Light preview](assets/fluent-gallery-light.png) ·
[Basic Input, Selection and Text](assets/fluent-input-preview.png) ·
[Collections and Navigation](assets/fluent-collections-preview.png) ·
[Menus, Dialogs and Status](assets/fluent-surfaces-preview.png)

## Available controls

| Area | Public controls |
| --- | --- |
| Actions | `FluentButton`, `FluentToggleButton`, `FluentSplitButton`, `FluentHyperlink` |
| Selection | `FluentCheckBox`, `FluentRadioButton`, `FluentSwitch`, `FluentSlider`, `FluentTag`, `FluentComboBox`, `FluentAutoComplete`, `FluentDatePicker`, `FluentTimePicker`, `FluentCalendar` |
| Text and numbers | `FluentTextInput`, `FluentPasswordBox`, `FluentSearchBox`, `FluentTextArea`, `FluentSpinBox`, `FluentDoubleSpinBox` |
| Collections | `FluentTreeView`, `FluentDataGrid`, `FluentListView`, `FluentPagination`, `FluentPagingProxyModel` |
| Navigation | `FluentNavigationView`, `FluentTabView`, `FluentBreadcrumb` |
| Menus and commands | `FluentMenu`, `FluentMenuBar`, `FluentCommandBar` |
| Dialogs and flyouts | `FluentDialog`, `FluentFlyout`, `FluentTeachingTip`, `FluentToolTip` |
| Status and info | `FluentInfoBar`, `FluentToast`, `FluentToastManager`, `FluentProgressBar`, `FluentProgressRing`, `FluentSpinner`, `FluentBadge`, `FluentAvatar`, `FluentEmptyState`, `FluentSkeleton` |
| Layout | `FluentCard`, `FluentExpander`, `FluentAccordion`, `FluentSplitter`, `FluentScrollArea`, `FluentScrollBar`, `FluentDivider`, `FluentLabel` |

`FluentNumberBox` names the decimal `FluentDoubleSpinBox`.
`FluentToken` names the dismissable `FluentTag`.
`FluentToolBar`, `FluentPivot`, `FluentContentDialog`, and `FluentMessageBar`
alias `FluentCommandBar`, `FluentTabView`, `FluentDialog`, and `FluentInfoBar`
respectively.

## Quick start in another CMake project

Place VizKit in a subdirectory such as `third_party/vizkit`. The host links
one static target and inherits its include path and Qt Widgets dependency.

```cmake
cmake_minimum_required(VERSION 3.16)
project(Notebook LANGUAGES CXX)

set(VIZKIT_COMPONENT_TOPOLOGY OFF CACHE BOOL "")
set(VIZKIT_COMPONENT_ORBITTRACE OFF CACHE BOOL "")
add_subdirectory(third_party/vizkit)

add_executable(Notebook main.cpp)
target_link_libraries(Notebook PRIVATE vizkit::fluent)
```

Configure from an x64 MSVC prompt with `-DCMAKE_PREFIX_PATH=<Qt 5.12 x64 kit>`.
The built example is `VizKitFluentQuickStart`. Use its main as a starting point
for `main.cpp`. [QuickStart.cpp](../widgets/fluent/examples/QuickStart.cpp)

```cpp
#include <vizkit/fluent/Fluent.h>

using namespace vizkit::fluent;
auto& theme = FluentTheme::instance();  // After QApplication is constructed.
theme.setMode(FluentTheme::Mode::System);
auto* title = new FluentTextInput(parent);
title->setAccessibleName(QStringLiteral("Notebook title"));
auto* save = new FluentButton(QStringLiteral("Save"), parent);
save->setAppearance(FluentButton::Appearance::Primary);
```

Add the controls to the host layout. For Qt-painted parts of the host window,
apply `theme.tokens().widgetPalette()` initially and on `themeChanged`.
Give icon-only buttons and unlabeled fields an accessible name. Use an
accessible description for extra instructions such as picker shortcuts.

## Architecture

```mermaid
flowchart LR
    Host[Host selects theme, accent and motion] --> Theme[FluentTheme]
    Theme --> Tokens[FluentTokens and QPalette]
    Theme --> State[FluentControl and FluentAnimation]
    Qt[Qt Widgets input and accessibility] --> Controls[Fluent controls]
    Tokens --> Controls
    State --> Controls
    Icons[FluentIcons or host providers] --> Controls
    Controls --> Paint[QPainter and native text layout]
    Controls --> Popup[FluentPopupSurface]
```

- `FluentTheme` owns the live tokens on the GUI thread. On Windows, System mode
  follows the Windows app theme preference and checks it once per second while
  selected. The application window palette supplies the fallback on other
  platforms or if Windows has no preference. Accent overrides regenerate the
  brand ramp. `reduceMotion` finishes transitions and leaves busy indicators in
  a steady pose.
- Controls use Qt logical pixels and expose `FluentSize` through `controlSize`.
  The standard heights are 24, 32 and 40 logical pixels. New appearance and
  state properties use typed enums, a getter, a setter and a notify signal.
  Inherited Qt properties and signals continue to provide behavior such as
  value changes, text validation, tab order and button activation.
- Use `FluentControl` for hover, press and keyboard-focus visuals and theme
  repaint. Use `FluentStyleHelper` for rounded surfaces, focus rings, shadows,
  elision and state overlays. Text edits use the Qt editor for input methods,
  selection, caret rendering and undo. Numeric edits use Qt validators and
  repeat stepping. Focusable fields use a shared two-tone keyboard ring and
  retain a visible validation stripe. The typography ramp follows the library's
  specified metrics. [Fluent color](https://fluent2.microsoft.design/color/) ·
  [Fluent shapes](https://fluent2.microsoft.design/shapes/) ·
  [Fluent typography](https://fluent2.microsoft.design/typography) ·
  [Windows keyboard interactions](https://learn.microsoft.com/en-us/windows/uwp/design/input/keyboard-interactions)
- `FluentIcons::registerIcon` accepts a painter callback, a `QIcon`, or a
  pixmap callback with logical dimensions, device pixel ratio and ink color.
  Registry names are case-insensitive and may override built-ins. Providers
  are registered and painted on the GUI thread. Unregister a name to restore
  the built-in painter. Update existing widgets after changing providers.
- `FluentPopupSurface` fits within the available screen and dismisses on
  outside press or Escape. Use a passive surface for noninteractive text.
  Picker surfaces use `FocusMode::KeepAnchorFocus` with a nonactivating
  window and route navigation through the native editor or the dropdown.
  `FluentToolTip` attaches to an owning widget and supports hover, keyboard
  focus and explicit anchoring. SplitButton accepts a caller-owned `QMenu`.
  `FluentMenu` derives from `QMenu` and uses the shared surface painter.
- `FluentTextInput` reparents its `contentBefore` and `contentAfter`
  widgets. Replacing a slot schedules the previous widget for deletion.
  `FluentHyperlink` emits `activated(QUrl)` for the host to route.
  A dismissable tag emits `dismissed()` for the host to update its model
  and decide when to remove the widget.

## Pickers and collection models

Pickers read column zero of the model root. Use `setItems(QStringList)` for
plain options or `setModel()` for a host-owned model. Both support the
outline, underline and filled fields, validation, loading, and single or
multiple selection. Use `setCurrentIndex()` for a single row or
`setSelectedIndexes()` for a set of source indexes. `selectionChanged`
reports the sources in selection order. `activated` reports user choice,
including when the user toggles an option off. A model reset clears the
selection. An insertion or move preserves the selected item when the
model maintains persistent indexes.

In an open picker, arrow keys and Home/End move the highlight, Enter
chooses it, and Escape dismisses the popup. Alt+Down opens or closes it.
Tab accepts the highlight in single-select mode and advances focus.
The editable picker filters the primary and secondary text using
case-insensitive substring matches. `matchRanges()` returns UTF-16
`(start, length)` pairs. The editable multi-select field has a scrollable
tag strip in its leading adornment slot. Use the remove buttons or
Backspace in an empty editor to remove a tag. The non-editable multi-select
field displays the selected names or a count when they exceed its width.
`FluentComboboxEdit` aliases `FluentAutoComplete`.
[Fluent 2 Combobox](https://fluent2.microsoft.design/components/web/react/core/combobox/usage)
[Fluent 2 Dropdown](https://fluent2.microsoft.design/components/web/react/core/dropdown/usage)

The views use Qt's model and selection APIs. Leave optional roles unset
for ordinary Qt models. Set `Qt::DisplayRole` for the primary label,
`Qt::DecorationRole` for a `QIcon` or `QPixmap`, `Qt::ToolTipRole` for a
custom tooltip, and `Qt::CheckStateRole` with checkable item flags for
editable item checks.

| Optional role from `FluentItemRoles.h` | Data and behavior |
| --- | --- |
| `IconNameRole`, `AvatarTextRole` | Registered icon name or avatar initials |
| `SecondaryTextRole`, `GroupRole` | Supporting line, or a header for consecutive picker items with the same group |
| `AsideTextRole`, `CountRole` | Trailing tree text and badge |
| `LoadingRole` | Boolean for a tree placeholder row. Use a non-selectable row with a display label |
| `CellKindRole` | Integer value of `FluentCellKind`. Text, Number, Avatar, Status, RelativeTime, or Progress |
| `CellValueRole`, `StatusRole` | `QDateTime` for relative time, integer 0–100 for progress, or integer `FluentStatus` for badge tone |
| `SortValueRole` | Sort key for DataGrid. Falls back to `CellValueRole` or display data |

Tree models can implement Qt's `hasChildren()`, `canFetchMore()`, and
`fetchMore()` to insert a temporary loading row and replace it with real
children. The view animates the chevron and the temporary row. The model
owns the fetch and replacement. Use `expandAll()` and `collapseAll()` on
loaded nodes. ListView supports Qt selection modes and exposes an
`emptyState()` for host text and an optional action.
[Fluent 2 Tree](https://fluent2.microsoft.design/components/web/react/core/tree/usage/)
[Fluent 2 List](https://fluent2.microsoft.design/components/web/react/core/list/usage/)

DataGrid installs an internal sort proxy for ordinary source models.
Use `sourceModel()`, `toSourceIndex()`, and `fromSourceIndex()` when
moving between host data and view indexes. The optional checkbox column
reflects Qt row selection. Its header selects the selectable rows in the
current root or visible page. Selection state for other pages belongs in
the host model. Row selection is separate from check-state data roles.
Sorting updates the header indicator, and section boundaries support
native column resizing. `setLoading(true)` covers the body with
skeleton rows, and `emptyState()` is available for a zero-row model.

For paging, put an optional sort/filter proxy upstream of
`FluentPagingProxyModel`, then pass the paging proxy to DataGrid. Sorting
requests pass through to the upstream model before the page window is
applied. Use a sortable upstream model or configure an upstream
`QSortFilterProxyModel` when the source model has no `sort()` implementation.
The paging proxy uses one-based page numbers. An empty model reports
`pageCount() == 0` and keeps `page() == 1`. Changing page size keeps the
previous first row on the new page when that row is still available.
Wire `pageChanged` both ways and connect the model's `pageCountChanged`
to the pagination widget. With a supplied paging proxy, DataGrid's
source-index helpers use the paging proxy directly. Map farther upstream
with the Qt proxy APIs.

## Desktop controls

| Control | Host API and behavior |
| --- | --- |
| Menu and MenuBar | Add ordinary Qt actions, labeled sections, separators and submenus. Use `QActionGroup` for exclusive choices, `setDanger()` for destructive styling, and `setIconName()` for icons from the shared registry. Use `openBelow(anchor)` for button menus or `popup(globalPoint)` for context menus. |
| CommandBar | Add QAction objects through `addPrimaryAction()` and `addOverflowAction()`. The convenience overload creates an action owned by the bar. An existing QAction keeps its owner. Menus and command buttons share checked, enabled and visible states. Primary actions move into More as space narrows. |
| NavigationView | Add items, section headers and footer items. Attach a page to each item to use the built-in stack, or handle `itemInvoked(index)` to route externally. `currentChanged` reports selection changes. Expanded shows labels, Compact starts with an icon rail, and Minimal starts with the pane closed. The pane toggle expands the content within the host layout. Up/Down moves focus, and Enter or Space invokes an item. |
| TabView and Breadcrumb | Tabs use the Qt page API, including close requests and optional reordering. Handle `addRequested` and `tabCloseRequested` to update the pages. Use `setItems()` on Breadcrumb and handle `itemActivated(index)` for routing to an ancestor. |
| Card and Expander | `setContentWidget()` takes ownership of each body and deletes the previous body when replaced. Cards expose elevation and action slots. Accordion sections are exclusive by default. Expander follows the global reduced-motion preference. |
| Splitter, ScrollArea and ScrollBar | Drag the divider or tab to it and use arrows along its axis. Hold Shift for larger steps. Use `FluentScrollBar::installOn(area)` before connecting host observers to the scrollbars. The helper replaces the bars and preserves their range, value, stepping and focus policy. Standalone scrollbars are keyboard focusable. The thin handles grow on hover and reserve a narrow gutter. Collection views and TextArea install these bars internally. |
| Dialog | Use `open()` and connect to `finished(int)`. Primary returns `Accepted`, secondary returns `FluentDialog::Secondary`, and Close or Escape returns `Rejected`. Enter invokes the default action. Empty button text hides its slot. A parented dialog dims its owning window while open. |
| Flyout and TeachingTip | Provide content or title/message/actions, then call `showFor(anchor)`. The arrow points to the anchor. Escape and outside press dismiss the surface. A tooltip is passive and opens on hover or keyboard focus. |
| InfoBar and Toast | Set severity, title and message. An InfoBar supports action widgets and can be shown again with `setOpen(true)`. A window-owned ToastManager stacks up to three notifications at the trailing bottom corner and dismisses the oldest on overflow. Pass zero milliseconds to keep a toast until dismissal. |

[Fluent 2 Dialog](https://fluent2.microsoft.design/components/web/react/core/dialog/usage)
· [Fluent 2 Popover](https://fluent2.microsoft.design/components/web/react/core/popover/usage)
· [Fluent 2 Toast](https://fluent2.microsoft.design/components/web/react/core/toast/usage)
· [Windows NavigationView](https://learn.microsoft.com/windows/apps/design/controls/navigationview)
· [Windows CommandBar](https://learn.microsoft.com/en-us/windows/apps/design/controls/command-bar)

### Date and time

`FluentDatePicker` accepts a localized date with a four-digit year or ISO
`yyyy-MM-dd`. `FluentTimePicker` accepts the localized short time or
`H:mm` and stores hours and minutes. Both support empty values. Enter or
focus loss commits a valid edit. Invalid text gets an error state while
the value property retains the previous valid selection.

F4 or Alt+Down opens the picker. In Calendar, arrows move the cursor,
Home/End move within the week, Page Up/Down changes month, and Ctrl with
Page Up/Down changes year. Enter or Space chooses a date. The time popup
edits hour and minute in 24-hour format and commits with Enter or Apply.
Escape dismisses the open popup. Use `setDateRange(first, last)` to cap the
calendar and date field to an inclusive window. [Windows date and time controls](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/date-and-time)

## Add a control and a Gallery page

1. Put `FluentXxx.h` under `widgets/fluent/include/vizkit/fluent` and choose
   the Qt base with matching behavior. List the header and implementation
   in the component CMake file and add the include to `Fluent.h`.
2. Use the state helper and token roles in painting. Add a behavior check and
   a light/dark grab in the corresponding suite under `widgets/fluent/tests`.
3. Add a page entry in `widgets/fluent/examples/GalleryPages.cpp` or
   `DesktopPages.cpp` with a unique capture ID, category, name, description,
   icon and factory. The optional keywords field adds searchable aliases.
   Build a sample panel in the factory. The Home grid, search and smoke run
   read the registry.

## Build and view

Enable `VIZKIT_COMPONENT_FLUENT`, `VIZKIT_BUILD_EXAMPLES`, and
`VIZKIT_BUILD_TESTS`. The Gallery executable is under `bin` in the build
directory. Use the Qt 5.12 MSVC x64 kit in `PATH` for a development launch.
The optional `deploy-fluent` target places the Release executable and its
Qt DLLs and Windows platform plugin under the build's `fluent-gallery`
directory by default. The destination is `VIZKIT_FLUENT_DEPLOY_DIR`.

```powershell
ctest --test-dir build-fluent --output-on-failure
.\build-fluent\bin\VizKitFluentGallery.exe --smoke .\build-fluent\gallery-capture
```

The smoke run captures the launcher window, full Home content, 52 component
pages, and interactive surfaces in light and dark. It records pixel
dimensions and device pixel ratios in `motion-check.txt`. Set
`QT_SCALE_FACTOR` to `1`, `1.5`, or `2` to repeat at a specific scale.
Both executables accept `--auto-exit <milliseconds>`. Set
`QT_QPA_PLATFORM=offscreen` for a headless timed launch.

The `fluent_control_tokens` CTest checks library source for literal colors and
direct pixel sizes in common geometry and font calls. Token definitions and the
painter coordinate system for original icons are outside its scan.

## Current limits

- Calendar selects one date. The date range limits which days can be selected.
- Navigation items are flat and can be separated by group headers. Minimal
  mode expands in the host layout.
- The Gallery exercises horizontal tabs and local reordering. Native Windows
  popup focus, mixed-monitor DPI transitions, and Narrator still need on-screen
  acceptance. The offscreen checks cover fixed DPR and Qt accessibility metadata.
