#include "GalleryPages.h"

#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentFramelessWindow.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentProgressBar.h>
#include <vizkit/fluent/FluentSearchBox.h>
#include <vizkit/fluent/FluentStatusBar.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentTitleBar.h>
#include <QApplication>
#include <QStyle>
#include <QVBoxLayout>

using namespace vizkit::fluent;

namespace gallery {
namespace {

FluentTitleBar* populateWindow(QWidget* surface)
{
    auto& theme = FluentTheme::instance();
    const auto applyTheme = [surface, &theme] { surface->setPalette(theme.tokens().widgetPalette()); };
    QObject::connect(&theme, &FluentTheme::themeChanged, surface, applyTheme);
    applyTheme();
    surface->setAutoFillBackground(true);

    auto* layout = new QVBoxLayout(surface);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* title = new FluentTitleBar(surface);
    title->setTitle(QStringLiteral("便笺工作区"));
    title->setIcon(QApplication::style()->standardIcon(QStyle::SP_FileIcon));
    auto* search = new FluentSearchBox;
    search->setControlSize(FluentSize::Small);
    search->setPlaceholderText(QStringLiteral("搜索便笺"));
    search->setAccessibleName(search->placeholderText());
    search->setFixedWidth(220);
    title->setCenterWidget(search);
    layout->addWidget(title);

    auto* body = new QVBoxLayout;
    body->setContentsMargins(20, 16, 20, 16);
    body->setSpacing(8);
    auto* heading = new FluentLabel(QStringLiteral("项目笔记"));
    heading->setTextStyle(FluentTextStyle::Subtitle1);
    body->addWidget(heading);
    auto* caption = new FluentLabel(QStringLiteral("在标题栏中搜索便笺，或在状态栏查看同步进度。"));
    caption->setTone(FluentLabel::Tone::Secondary);
    caption->setWordWrap(true);
    body->addWidget(caption);
    auto* progressMode = new FluentButton(QStringLiteral("切换进度模式"));
    progressMode->setObjectName(QStringLiteral("gallery-progress-mode"));
    progressMode->setAppearance(FluentButton::Appearance::Subtle);
    body->addWidget(progressMode, 0, Qt::AlignLeft);
    body->addStretch();
    layout->addLayout(body, 1);

    auto* status = new FluentStatusBar(surface);
    status->addLeftItem(QStringLiteral("就绪"));
    status->addRightItem(QStringLiteral("3 条便笺"));
    status->addRightItem(QStringLiteral("同步中"));
    using Mode = FluentStatusBar::ProgressMode;
    status->setProgressMode(Mode::Determinate);
    status->progressBar()->setValue(64);
    layout->addWidget(status);

    QObject::connect(search, &FluentSearchBox::searchRequested, status, [status](const QString& query) {
        status->showMessage(query.trimmed().isEmpty() ? QStringLiteral("请输入搜索词。") :
                            QStringLiteral("已提交搜索：%1").arg(query), 2800);
    });
    QObject::connect(progressMode, &FluentButton::clicked, status, [status] {
        const bool busy = status->progressMode() == Mode::Determinate;
        status->setProgressMode(busy ? Mode::Indeterminate : Mode::Determinate);
        if (!busy)
            status->progressBar()->setValue(64);
        status->showMessage(busy ? QStringLiteral("正在检查同步状态…") : QStringLiteral("同步进度为 64%。"), 2200);
    });
    return title;
}

class ChromeDemo final : public QWidget
{
public:
    explicit ChromeDemo(QWidget* parent) : QWidget(parent, Qt::Window)
    {
        setObjectName(QStringLiteral("windowChromeDemo"));
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(QStringLiteral("便笺工作区"));
        resize(720, 430);
        auto* title = populateWindow(this);
        setWindowIcon(title->icon());
        chrome_ = new FluentFramelessWindow(this, title);
    }

protected:
    bool nativeEvent(const QByteArray& type, void* message, long* result) override
    {
        return (chrome_ && chrome_->nativeEvent(type, message, result)) || QWidget::nativeEvent(type, message, result);
    }

private:
    FluentFramelessWindow* chrome_ = nullptr;
};

} // namespace

void windowChrome(QVBoxLayout* page)
{
    auto* sample = samplePanel(page, QStringLiteral("标题栏和状态栏预览"),
        QStringLiteral("搜索框位于标题栏中央。状态栏两侧可以放置文字和控件，中间显示临时消息和进度。"));
    auto* preview = new QWidget(sample->parentWidget());
    auto* title = populateWindow(preview);
    sample->addWidget(preview);
    auto* status = preview->findChild<FluentStatusBar*>();
    const auto showRequest = [status](const QString& action) {
        status->showMessage(QStringLiteral("%1：请在独立窗口中体验。").arg(action), 2600);
    };
    QObject::connect(title, &FluentTitleBar::minimizeRequested, status, [showRequest] { showRequest(QStringLiteral("最小化")); });
    QObject::connect(title, &FluentTitleBar::maximizeRequested, status, [showRequest] { showRequest(QStringLiteral("最大化")); });
    QObject::connect(title, &FluentTitleBar::closeRequested, status, [showRequest] { showRequest(QStringLiteral("关闭")); });

    auto* native = samplePanel(page, QStringLiteral("独立窗口"),
        QStringLiteral("在 Windows 上，拖动标题栏空白处可移动窗口，双击可最大化或还原，拖动边缘或四角可调整大小。"
                       "在支持 Snap Layouts 的 Windows 11 上，将指针停在最大化按钮上可选择贴靠布局。"
                       "其他平台或禁用无边框模式时，系统边框和窗口按钮会接管这些操作。"));
    auto* open = new FluentButton(QStringLiteral("打开无边框演示窗口"));
    open->setAppearance(FluentButton::Appearance::Primary);
    native->addWidget(open, 0, Qt::AlignLeft);
    QObject::connect(open, &FluentButton::clicked, open, [open] {
        auto* gallery = open->window();
        auto* demo = gallery->findChild<QWidget*>(QStringLiteral("windowChromeDemo"), Qt::FindDirectChildrenOnly);
        if (!demo)
            demo = new ChromeDemo(gallery);
        if (demo->isMinimized())
            demo->setWindowState(demo->windowState() & ~Qt::WindowMinimized);
        demo->show();
        demo->raise();
        demo->activateWindow();
    });
}

} // namespace gallery
