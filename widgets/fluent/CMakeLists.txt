set(fluent_headers
    Fluent FluentTheme FluentTokens FluentStyleHelper FluentIcons FluentAnimation FluentControl
    FluentPopupSurface FluentToolTip
    FluentButton FluentToggleButton FluentSplitButton FluentHyperlink
    FluentCheckBox FluentRadioButton FluentSwitch FluentSlider
    FluentTimeline
    FluentPlaybackClock
    FluentTextInput FluentPasswordBox FluentSearchBox FluentTextArea
    FluentSpinBox FluentDoubleSpinBox FluentNumberBox
    FluentUnitSpinBox FluentUnitTable FluentRangeSlider
    FluentProgressBar FluentProgressRing FluentSpinner
    FluentBadge FluentTag FluentToken FluentAvatar FluentDivider FluentLabel
    FluentItemRoles FluentEmptyState FluentSkeleton FluentListView FluentTreeView FluentDataGrid
    FluentPagination FluentPagingProxyModel
    FluentPropertyGrid
    FluentLogConsole
    FluentAxis FluentChartMath FluentChartModel FluentChartModelAdapter FluentRingBuffer FluentChartBase
    FluentLineChart FluentRealtimeChart FluentAreaChart FluentBarChart FluentScatterChart
    FluentPieChart FluentSparkline FluentSparklineDelegate
    FluentComboBox FluentAutoComplete FluentComboboxEdit
    FluentMenu FluentMenuBar FluentCommandBar FluentToolBar
    FluentNavigationView FluentTabView FluentPivot FluentBreadcrumb
    FluentDockManager
    FluentTitleBar FluentStatusBar FluentFramelessWindow
    FluentExpander FluentAccordion FluentCard FluentSplitter FluentScrollBar FluentScrollArea
    FluentDialog FluentContentDialog FluentFlyout FluentTeachingTip FluentInfoBar FluentMessageBar FluentToast
    FluentCalendar FluentDatePicker FluentTimePicker
)
list(TRANSFORM fluent_headers PREPEND "include/vizkit/fluent/")
list(TRANSFORM fluent_headers APPEND ".h")
vizkit_add_widget(fluent
    ${fluent_headers}
    src/foundation/FluentTokens.cpp
    src/foundation/FluentTheme.cpp
    src/foundation/FluentStyleHelper.cpp
    src/foundation/FluentIcons.cpp
    src/foundation/FluentAnimation.cpp
    src/foundation/FluentControl.cpp
    src/foundation/FluentPopupSurface.cpp
    src/controls/Buttons.cpp
    src/controls/Selection.cpp
    src/controls/FluentTimeline.cpp
    src/controls/FluentPlaybackClock.cpp
    src/controls/Editors.cpp
    src/controls/SpinBoxes.cpp
    src/controls/FluentUnitSpinBox.cpp
    src/controls/FluentUnitTable.cpp
    src/controls/FluentRangeSlider.cpp
    src/controls/Progress.cpp
    src/controls/Indicators.cpp
    src/collections/CollectionPainting.cpp
    src/collections/ListsAndTrees.cpp
    src/collections/States.cpp
    src/collections/DataGrid.cpp
    src/collections/PropertyGrid.cpp
    src/collections/FluentLogConsole.cpp
    src/collections/Pagination.cpp
    src/collections/PickerPopup.cpp
    src/collections/Pickers.cpp
    src/charts/FluentAxis.cpp
    src/charts/ChartAxes.cpp
    src/charts/FluentChartMath.cpp
    src/charts/FluentChartModel.cpp
    src/charts/FluentChartModelAdapter.cpp
    src/charts/FluentChartBase.cpp
    src/charts/FluentLineChart.cpp
    src/charts/FluentRealtimeChart.cpp
    src/charts/FluentAreaChart.cpp
    src/charts/FluentBarChart.cpp
    src/charts/FluentScatterChart.cpp
    src/charts/FluentPieChart.cpp
    src/charts/FluentSparkline.cpp
    src/commanding/Menus.cpp
    src/commanding/CommandBar.cpp
    src/layout/NavigationView.cpp
    src/layout/TabsAndBreadcrumb.cpp
    src/layout/FluentTitleBar.cpp
    src/layout/FluentStatusBar.cpp
    src/layout/FluentFramelessWindow.cpp
    src/layout/FluentDockManager.cpp
    src/layout/CardsAndExpanders.cpp
    src/layout/ScrollAndSplit.cpp
    src/surfaces/DialogsAndFlyouts.cpp
    src/surfaces/Messages.cpp
    src/pickers/Calendar.cpp
    src/pickers/DateTimePickers.cpp
)
set_target_properties(vizkit_fluent PROPERTIES AUTOMOC ON)
if(MSVC)
    target_compile_options(vizkit_fluent PRIVATE /W4)
endif()

if(WIN32)
    target_link_libraries(vizkit_fluent PRIVATE dwmapi user32)
endif()
