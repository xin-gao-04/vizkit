#include "GalleryPages.h"

#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentDockManager.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentSlider.h>
#include <vizkit/fluent/FluentTextArea.h>
#include <vizkit/fluent/FluentTreeView.h>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QStandardItemModel>
#include <QVBoxLayout>

using namespace vizkit::fluent;

namespace gallery {
namespace {

using Area = FluentDockManager::Area;

FluentTextArea* editor(const QString& name, const QString& text, bool readOnly = false)
{
    auto* view = new FluentTextArea;
    view->setAccessibleName(name);
    view->setPlainText(text);
    view->setReadOnly(readOnly);
    return view;
}

} // namespace

void dockLayouts(QVBoxLayout* page)
{
    auto* sample = samplePanel(page, QStringLiteral("编辑器工作区"),
        QStringLiteral("拖动面板标题栏，松手即可停靠。拖到中央可加入文档页签，拖到另一个面板的标题栏可与它分组。"
                       "点击标题栏的窗口按钮可浮动或停靠，浮动后也能拖回工作区。"));

    auto* actions = new QHBoxLayout;
    auto* save = new FluentButton(QStringLiteral("保存布局"));
    auto* restore = new FluentButton(QStringLiteral("恢复布局"));
    auto* reset = new FluentButton(QStringLiteral("重置"));
    auto* reopen = new FluentButton(QStringLiteral("重新打开已关闭面板"));
    save->setAppearance(FluentButton::Appearance::Primary);
    for (auto* button : {save, restore, reset, reopen})
        actions->addWidget(button);
    actions->addStretch();
    sample->addLayout(actions);

    auto* host = new FluentDockManager(sample->parentWidget());
    host->setAccessibleName(QStringLiteral("停靠布局示例"));
    host->setMinimumHeight(410);
    sample->addWidget(host);

    auto* explorer = new FluentTreeView;
    explorer->setAccessibleName(QStringLiteral("资源管理器"));
    explorer->setHeaderHidden(true);
    auto* model = new QStandardItemModel(explorer);
    auto* project = new QStandardItem(QStringLiteral("项目文件"));
    project->setEditable(false);
    model->appendRow(project);
    for (const auto& name : {QStringLiteral("界面设置"), QStringLiteral("样式设置"), QStringLiteral("资源")}) {
        auto* item = new QStandardItem(name);
        item->setEditable(false);
        project->appendRow(item);
    }
    explorer->setModel(model);
    explorer->expandAll();
    auto* left = host->addPanel(QStringLiteral("explorer"), QStringLiteral("资源管理器"), explorer, Area::Left);

    auto* properties = new QWidget;
    auto* form = new QVBoxLayout(properties);
    form->addWidget(new FluentLabel(QStringLiteral("缩放比例")));
    auto* zoom = new FluentSlider;
    zoom->setAccessibleName(QStringLiteral("缩放比例"));
    zoom->setRange(50, 150);
    zoom->setValue(100);
    form->addWidget(zoom);
    form->addStretch();
    auto* right = host->addPanel(QStringLiteral("properties"), QStringLiteral("属性"), properties, Area::Right);

    auto* bottom = host->addPanel(QStringLiteral("output"), QStringLiteral("输出"),
        editor(QStringLiteral("输出"), QStringLiteral("项目已打开。\n所有文件已同步。"), true), Area::Bottom);
    host->addPanel(QStringLiteral("interface"), QStringLiteral("界面设置"),
        editor(QStringLiteral("界面设置"), QStringLiteral("标题 = 编辑器\n主题 = 跟随系统\n缩放 = 100%")), Area::Center);
    host->addPanel(QStringLiteral("style"), QStringLiteral("样式设置"),
        editor(QStringLiteral("样式设置"), QStringLiteral("字体 = 系统默认\n行距 = 标准")), Area::Center);

    auto* status = new FluentLabel(QStringLiteral("保存后可恢复面板位置、关闭状态和页签顺序。"));
    status->setWordWrap(true);
    sample->addWidget(status);
    restore->setEnabled(false);
    reopen->setEnabled(false);
    const auto initial = host->saveLayout();
    QObject::connect(host, &FluentDockManager::layoutChanged, reopen, [host, reopen] {
        reopen->setEnabled(!host->closedPanelIds().isEmpty());
    });
    QObject::connect(save, &FluentButton::clicked, host, [host, restore, status] {
        restore->setProperty("savedLayout", host->saveLayout());
        restore->setEnabled(true);
        status->setText(QStringLiteral("已保存当前布局。"));
    });
    QObject::connect(restore, &FluentButton::clicked, host, [host, restore, status] {
        if (host->restoreLayout(restore->property("savedLayout").toByteArray()))
            status->setText(QStringLiteral("已恢复保存的布局。"));
    });
    const auto sizeDocks = [host, left, right, bottom] {
        host->resizeDocks({left, right}, {170, 175}, Qt::Horizontal);
        host->resizeDocks({bottom}, {110}, Qt::Vertical);
    };
    sizeDocks();
    QObject::connect(reset, &FluentButton::clicked, host, [host, initial, status, sizeDocks] {
        if (host->restoreLayout(initial)) {
            sizeDocks();
            status->setText(QStringLiteral("已重置为初始布局。"));
        }
    });
    QObject::connect(reopen, &FluentButton::clicked, host, [host, status] {
        for (const auto& id : host->closedPanelIds())
            host->reopenPanel(id);
        status->setText(QStringLiteral("已重新打开关闭的面板。"));
    });
}

} // namespace gallery
