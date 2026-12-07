#pragma once

#include <QTranslator>
#include <cstddef>

namespace gallery {

// Some demo text comes from Fluent widgets or shared page registrations.
class GalleryChinese final : public QTranslator
{
public:
    static QString caption(const char* source)
    {
        static constexpr Message captions[] = {
            {"Basic Input", "基础输入"},
            {"Selection", "选择"},
            {"Text", "文本"},
            {"Collections", "集合"},
            {"Charts", "图表"},
            {"Navigation", "导航"},
            {"Menus & Toolbars", "菜单与工具栏"},
            {"Dialogs & Flyouts", "对话框与浮层"},
            {"Status & Info", "状态与信息"},
            {"Layout", "布局"},
            {"Foundation", "基础样式"},
            {"Separate related content groups.", "分隔相关的内容组。"},
            {"Inspect ramps and semantic aliases.", "查看色阶和语义颜色别名。"},
            {"View styles and line heights.", "查看不同的文字样式和行高。"},
            {"Browse the built-in icon set.", "浏览内置图标。"},
        };
        const auto translated = lookup(captions, source);
        return translated.isNull() ? QString::fromUtf8(source) : translated;
    }

    bool isEmpty() const override { return false; }

    QString translate(const char* context, const char* source, const char*, int) const override
    {
        constexpr char fluentContext[] = "vizkit::fluent::";
        if (!context || !source ||
            (qstrncmp(context, fluentContext, sizeof(fluentContext) - 1) != 0 && qstrcmp(context, "FluentDataGrid") != 0))
            return {};

        if (qstrcmp(context, "vizkit::fluent::FluentTimeline") == 0) {
            static constexpr Message timeline[] = {
                {"Timeline", "时间轴"},
                {"Start", "起点"},
                {"End", "终点"},
                {"Play", "播放"},
                {"Pause", "暂停"},
                {"Loop", "循环"},
                {"Jump to start", "跳到起点"},
                {"Jump to end", "跳到终点"},
                {"Step back", "后退一步"},
                {"Step forward", "前进一步"},
                {"Playback speed", "播放速度"},
                {"Loop playback", "循环播放"},
                {"Space plays or pauses. Left and Right step. Home and End seek to the limits.",
                 "按空格播放或暂停，按左右方向键逐步移动，按 Home 或 End 跳到起点或终点。"},
            };
            return lookup(timeline, source);
        }

        if (qstrcmp(context, "vizkit::fluent::FluentLogConsole") == 0) {
            static constexpr Message logConsole[] = {
                {"Log console", "日志控制台"},
                {"Log entries", "日志列表"},
                {"Timestamp", "时间"},
                {"Level", "级别"},
                {"Source", "来源"},
                {"Message", "消息"},
                {"Jump to latest", "跳到最新"},
                {"Clear logs", "清空日志"},
                {"Search log messages", "搜索日志消息"},
                {"Regex", "正则表达式"},
                {"Use regular expression", "使用正则表达式"},
                {"Matches only", "仅显示匹配项"},
                {"Previous match", "上一处匹配"},
                {"Next match", "下一处匹配"},
                {"Search match position", "当前匹配位置"},
                {"Following latest", "跟随最新日志"},
                {"Auto-scroll paused", "已暂停自动滚动"},
                {"Copy selection", "复制选中日志"},
                {"Invalid regular expression", "正则表达式无效"},
            };
            return lookup(logConsole, source);
        }

        static constexpr Message controls[] = {
            {"Dismiss message", "关闭消息"},
            {"Cancel", "取消"},
            {"OK", "确定"},
            {"Dismiss tip", "关闭提示"},
            {"More commands", "更多命令"},
            {"Expanded", "已展开"},
            {"Collapsed", "已折叠"},
            {"Close tab", "关闭标签页"},
            {"Add tab", "添加标签页"},
            {"Date", "日期"},
            {"Enter a date or press Alt+Down to open the calendar.", "输入日期，或按 Alt+↓ 打开日历。"},
            {"Open calendar", "打开日历"},
            {"Time", "时间"},
            {"Enter a time or press Alt+Down to open the time picker.", "输入时间，或按 Alt+↓ 打开时间选择器。"},
            {"Choose time", "选择时间"},
            {"24-hour time", "24 小时制"},
            {"Hour", "小时"},
            {"Minute", "分钟"},
            {"Apply", "应用"},
            {"Pane divider", "窗格分隔条"},
            {"Use the arrow keys along the split axis to resize the panes.", "按分隔方向上的方向键调整窗格大小。"},
            {"Horizontal scroll position", "水平滚动位置"},
            {"Vertical scroll position", "垂直滚动位置"},
            {"Previous month", "上个月"},
            {"Next month", "下个月"},
            {"Dates", "日期"},
            {"Calendar days", "日历日期"},
            {"Use the arrow keys to browse and Enter to select a date.", "按方向键浏览日期，按 Enter 选择。"},
            {"Remove %1", "移除 %1"},
            {"Select an option", "请选择一项"},
            {", ", "、"},
            {"%n selected", "已选 %n 项"},
            {"Show options", "展开选项"},
            {"Hide options", "收起选项"},
            {"Type to filter", "输入文字筛选"},
            {"Available options", "可选项"},
            {"Loading options…", "正在加载选项…"},
            {"No matches", "无匹配结果"},
            {"No items to show", "暂无可显示的条目"},
            {"Nothing here yet", "这里还没有内容"},
            {"Loading", "加载中"},
            {"Collapse navigation", "折叠导航"},
            {"Expand navigation", "展开导航"},
            {"Select all rows on this page", "选择本页所有行"},
            {"No rows to show", "暂无可显示的行"},
            {"%1 min ago", "%1 分钟前"},
            {"%1 hr ago", "%1 小时前"},
            {"%1 d ago", "%1 天前"},
            {"Just now", "刚刚"},
            {"In %1 min", "%1 分钟后"},
            {"In %1 hr", "%1 小时后"},
            {"In %1 d", "%1 天后"},
            {"Clear text", "清除文本"},
            {"Show password", "显示密码"},
            {"Hide password", "隐藏密码"},
            {"Search", "搜索"},
            {"Submit search", "提交搜索"},
            {"More options", "更多选项"},
            {"Pages", "页码"},
            {"Previous page", "上一页"},
            {"Next page", "下一页"},
            {"Page %1, current", "当前页，第 %1 页"},
            {"Page %1", "第 %1 页"},
            {"No chart data", "暂无图表数据"},
            {"Latest %1, minimum %2, maximum %3", "最新值 %1，最小值 %2，最大值 %3"},
            {"Over range", "超出范围"},
            {"Use plus or minus to zoom, left or right to pan, and Home to reset.", "按加号或减号缩放，按 ← 或 → 平移，按 Home 复位。"},
            {"Chart", "图表"},
            {"Series %1", "序列 %1"},
        };

        return lookup(controls, source);
    }

private:
    struct Message { const char* source; const char* chinese; };

    template<std::size_t Count>
    static QString lookup(const Message (&messages)[Count], const char* source)
    {
        for (const auto& message : messages) {
            if (qstrcmp(source, message.source) == 0)
                return QString::fromUtf8(message.chinese);
        }
        return {};
    }
};

} // namespace gallery
