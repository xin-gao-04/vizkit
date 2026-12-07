# Fluent Gallery tour

`VizKitFluentGallery` opens the component catalog with collapsible navigation.
Press Ctrl+F to search and Enter to open the first match. The Settings entry
controls reduced motion. `VizKitFluentQuickStart` shows a small host window
with a text input and a live theme toggle.

The tour shows the Gallery's Chinese interface.

[Full tour (36 seconds)](assets/fluent-gallery.gif) · [Light preview](assets/fluent-gallery-light.png) · [Dark preview](assets/fluent-gallery-dark.png) · [Host API](fluent.md)

<table>
<tr>
<td><img src="assets/fluent-tour-home.gif" width="420" alt="Gallery Home, category navigation, and search"><br><strong>Home and search</strong> · Browse a category and open a search result.</td>
<td><img src="assets/fluent-tour-collections.gif" width="420" alt="DataGrid row selection and TreeView branch expansion"><br><strong>Collections</strong> · Select a row and expand a branch.</td>
</tr>
<tr>
<td><img src="assets/fluent-tour-inputs.gif" width="420" alt="TextInput, ComboBox dropdown, and AutoComplete filtering"><br><strong>Inputs</strong> · Open a dropdown and type to filter suggestions.</td>
<td><img src="assets/fluent-tour-dialogs.gif" width="420" alt="Gallery flyout, InfoBar messages, and CommandBar"><br><strong>Feedback and commands</strong> · Flyout, InfoBar, and CommandBar.</td>
</tr>
<tr>
<td><img src="assets/fluent-tour-charts-line.gif" width="420" alt="Line chart zoom and streaming Realtime Trend chart"><br><strong>Line and Realtime Trend</strong> · Zoom into readings and watch live samples.</td>
<td><img src="assets/fluent-tour-charts-more.gif" width="420" alt="Area, bar, scatter, pie, donut, and sparkline examples"><br><strong>More charts</strong> · Area, bar, scatter, pie and donut, and sparkline.</td>
</tr>
<tr>
<td><img src="assets/fluent-tour-theme.gif" width="420" alt="Gallery Home changes from light to dark with violet and teal accents"><br><strong>Theme and accent</strong> · Switch to dark and cycle accent colors on Home.</td>
<td><img src="assets/fluent-tour-log-console.gif" width="420" alt="FluentLogConsole streams logs, filters by level, and jumps between matches"><br><strong>FluentLogConsole</strong> · Stream logs, filter levels, and jump between matches.</td>
</tr>
<tr>
<td><img src="assets/fluent-tour-unit-inputs.gif" width="420" alt="Unit selector, range handles, and a property editor with units"><br><strong>Unit inputs</strong> · Switch units, move range handles, and edit a property.</td>
<td><img src="assets/fluent-tour-window-chrome.gif" width="420" alt="Fluent title and status bars show search feedback and sync progress"><br><strong>Window chrome</strong> · Search from the title bar and switch progress modes.</td>
</tr>
<tr>
<td><img src="assets/fluent-tour-timeline.gif" width="420" alt="FluentPlaybackClock advances and scrubs the FluentTimeline playhead"><br><strong>FluentTimeline</strong> · Play, scrub, and pause with FluentPlaybackClock.</td>
<td><img src="assets/fluent-tour-dock.gif" width="420" alt="A FluentDockManager panel floats, docks, and joins the document tabs"><br><strong>FluentDockManager</strong> · Float, dock, and tab a work panel.</td>
</tr>
</table>

## Capture from the Windows build

From the repository root, use the [Gallery runtime environment](fluent.md#build-and-view).
`--smoke` captures pages and interactive surfaces in light and dark. The tour
records numbered PNG frames offscreen at 12 fps.

```powershell
.\build\bin\VizKitFluentGallery.exe --smoke .\build\gallery-capture
.\build\bin\VizKitFluentGallery.exe --demo-tour .\build\gallery-tour
.\build\bin\VizKitFluentGallery.exe --demo-tour .\build\gallery-chart-clip --tour-clip charts-line
```

Available clips include `home`, `collections`, `inputs`, `dialogs`,
`charts-line`, `charts-more`, `theme`, `log-console`, `unit-inputs`,
`window-chrome`, `timeline` and `dock`.
