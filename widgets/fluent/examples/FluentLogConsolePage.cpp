#include "GalleryPages.h"

#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentLogConsole.h>
#include <vizkit/fluent/FluentSpinBox.h>
#include <QHBoxLayout>
#include <QRandomGenerator>
#include <QThread>
#include <QVBoxLayout>
#include <atomic>

using namespace vizkit::fluent;

namespace gallery {
namespace {

using Level = FluentLogConsole::Level;

struct Sample {
    Level level;
    const char* source;
    const char* message;
};

constexpr Sample samples[] = {
    {Level::Info, "network", "连接已建立，开始同步设置。"},
    {Level::Debug, "storage", "从本地缓存读取了最近打开的文件。"},
    {Level::Trace, "ui", "已刷新预览区域。"},
    {Level::Info, "scheduler", "同步任务已完成。"},
    {Level::Warn, "network", "同步响应较慢，稍后重试。"},
    {Level::Debug, "scheduler", "已将更新加入队列。"},
    {Level::Error, "storage", "无法保存草稿，磁盘空间不足。"},
    {Level::Info, "ui", "已应用新的显示设置。"},
    {Level::Trace, "network", "已发送连接检查请求。"},
    {Level::Info, "storage", "已保存更改。"},
    {Level::Warn, "scheduler", "上次同步尚未结束，已推迟本次任务。"},
    {Level::Error, "network", "连接超时，同步失败。"},
};

void appendSample(FluentLogConsole* console, const Sample& sample, const QDateTime& time)
{
    console->append(sample.level, QString::fromLatin1(sample.source), QString::fromUtf8(sample.message), time);
}

class LogProducer final : public QThread
{
public:
    explicit LogProducer(FluentLogConsole* console) : console_(console) {}
    ~LogProducer() override { stop(); }

    void stop()
    {
        requestInterruption();
        wait();
    }

    void setRate(int rate) { rate_.store(rate, std::memory_order_relaxed); }

protected:
    void run() override
    {
        int credit = 0;
        while (!isInterruptionRequested()) {
            credit += rate_.load(std::memory_order_relaxed);
            const int lines = credit / 50;
            credit %= 50;
            for (int i = 0; i < lines; ++i) {
                const auto index = QRandomGenerator::global()->bounded(int(sizeof(samples) / sizeof(samples[0])));
                appendSample(console_, samples[index], QDateTime::currentDateTime());
            }
            msleep(20);
        }
    }

private:
    FluentLogConsole* console_;
    std::atomic<int> rate_{100};
};

class LogDemo final : public FluentLogConsole
{
public:
    LogProducer producer{this};
};

} // namespace

void logConsole(QVBoxLayout* page)
{
    auto* sample = samplePanel(page, QStringLiteral("实时日志"),
        QStringLiteral("点击“开始生成”后，后台线程会持续写入示例日志。点击级别按钮可筛选，"
                       "按 Enter 或 F3 跳到下一处匹配，按住 Shift 则向前查找。"
                       "向上滚动可暂停跟随，回到底部或点击“跳到最新”即可恢复。选中日志后按 Ctrl+C 复制。"));

    auto* demo = new LogDemo;
    auto* controls = new QHBoxLayout;
    auto* generate = new FluentButton(QStringLiteral("开始生成"));
    generate->setObjectName(QStringLiteral("gallery-log-generate"));
    generate->setAppearance(FluentButton::Appearance::Primary);
    auto* rateLabel = new FluentLabel(QStringLiteral("生成速率（条/秒）"));
    auto* rate = new FluentSpinBox;
    rate->setRange(10, 1000);
    rate->setSingleStep(10);
    rate->setValue(100);
    rate->setAccessibleName(rateLabel->text());
    rateLabel->setBuddy(rate);
    controls->addWidget(generate);
    controls->addWidget(rateLabel);
    controls->addWidget(rate);
    controls->addStretch();
    sample->addLayout(controls);

    demo->setMinimumHeight(410);
    sample->addWidget(demo);
    const auto now = QDateTime::currentDateTime();
    int offset = -6000;
    for (const auto& line : samples) {
        appendSample(demo, line, now.addMSecs(offset));
        offset += 500;
    }
    demo->flushPending();
    demo->setSearchText(QStringLiteral("同步"));

    QObject::connect(generate, &FluentButton::clicked, demo, [demo, generate] {
        if (demo->producer.isRunning()) {
            demo->producer.stop();
            generate->setText(QStringLiteral("开始生成"));
        } else {
            demo->producer.start();
            generate->setText(QStringLiteral("停止生成"));
        }
    });
    QObject::connect(rate, QOverload<int>::of(&FluentSpinBox::valueChanged), demo, [demo](int value) {
        demo->producer.setRate(value);
    });
}

} // namespace gallery
