#include "GalleryPages.h"
#include <vizkit/fluent/Fluent.h>

#include <QGridLayout>
#include <QVBoxLayout>

namespace gallery {
namespace {

using namespace vizkit::fluent;

struct Sample
{
    const char* label;
    const char* category;
    const char* unit;
    double value;
    double step;
};

void addUnitSample(QGridLayout* rows, int row, int column, const Sample& sample)
{
    const auto label = QString::fromUtf8(sample.label);
    const auto category = QString::fromLatin1(sample.category);
    const auto unit = QString::fromLatin1(sample.unit);
    auto* name = new FluentLabel(label);
    auto* input = new FluentUnitSpinBox;
    input->setControlSize(FluentSize::Small);
    input->setAccessibleName(label);
    input->setAccessibleDescription(QStringLiteral("可输入数值和单位，也可按上下方向键调整。"));
    input->setUnitCategory(category);
    input->setDisplayUnit(unit);
    input->setSingleStep(sample.step);
    input->setValue(sample.value);

    QStringList symbols;
    for (const auto& entry : FluentUnitTable::category(category).units)
        symbols.append(entry.symbol);
    auto* combo = new FluentComboBox;
    combo->setObjectName(QStringLiteral("gallery-display-unit-") + category);
    combo->setControlSize(FluentSize::Small);
    combo->setItems(symbols);
    combo->setCurrentIndex(symbols.indexOf(unit));
    combo->setAccessibleName(QStringLiteral("%1的显示单位").arg(label));
    QObject::connect(combo, &FluentComboBox::currentIndexChanged, input, [input, symbols](int index) {
        input->setDisplayUnit(symbols.value(index));
    });
    rows->addWidget(name, row, column);
    rows->addWidget(input, row, column + 1);
    rows->addWidget(combo, row, column + 2);
}

} // namespace

void unitInputs(QVBoxLayout* page)
{
    auto* units = samplePanel(page, QStringLiteral("FluentUnitSpinBox"),
        QStringLiteral("输入 1.2 km 或 1,200 m，按 Enter 确认。右侧可切换显示单位。左右拖动单位标签可调值，按住 Shift 微调，按住 Ctrl 加大步长。"));
    auto* rows = new QGridLayout;
    rows->setHorizontalSpacing(FluentTokens::space(FluentSpace::M));
    rows->setVerticalSpacing(FluentTokens::space(FluentSpace::Xs));
    rows->setColumnStretch(1, 2);
    rows->setColumnStretch(4, 2);
    units->addLayout(rows);
    const Sample samples[] = {
        {"距离", "length", "km", 1200.0, 10.0},
        {"时长", "time", "min", 150.0, 1.0},
        {"角度", "angle", "deg", -3.5, 0.5},
        {"速度", "speed", "km/h", 25.0, 1.0},
        {"频率", "frequency", "kHz", 4400.0, 100.0}
    };
    for (int i = 0; i < int(sizeof(samples) / sizeof(samples[0])); ++i)
        addUnitSample(rows, i % 3, i / 3 * 3, samples[i]);

    auto* range = samplePanel(page, QStringLiteral("FluentRangeSlider"),
        QStringLiteral("拖动手柄调整上下限，拖动蓝色区间可整体平移。按 Tab 在手柄之间切换，再用方向键调整。"));
    auto* slider = new FluentRangeSlider;
    slider->setAccessibleName(QStringLiteral("选取百分比范围"));
    slider->setRange(0, 100);
    slider->setMinimumGap(10);
    slider->setValues(25, 70);
    slider->setSingleStep(5);
    slider->setTickInterval(10);
    slider->setTickPosition(QSlider::TicksBelow);
    slider->setValueLabelsVisible(true);
    slider->setLabelFormatter([](int value) { return QStringLiteral("%1%").arg(value); });
    range->addWidget(slider);

    auto* properties = samplePanel(page, QStringLiteral("FluentPropertyGrid"),
        QStringLiteral("表格可用不同单位显示数值，提交时统一保存为米或秒。"));
    auto* grid = new FluentPropertyGrid;
    grid->setAccessibleName(QStringLiteral("带单位的属性"));
    grid->setSearchPlaceholderText(QStringLiteral("搜索属性"));
    grid->setColumnTitles(QStringLiteral("属性"), QStringLiteral("值"));
    grid->setFixedHeight(168);
    FluentPropertyDescriptor distance;
    distance.id = QStringLiteral("distance");
    distance.displayName = QStringLiteral("距离");
    distance.category = QStringLiteral("参数");
    distance.value = 1200.0;
    distance.minimum = 0.0;
    distance.maximum = 5000.0;
    distance.step = 10.0;
    distance.unitCategory = QStringLiteral("length");
    distance.unit = QStringLiteral("km");
    FluentPropertyDescriptor duration;
    duration.id = QStringLiteral("duration");
    duration.displayName = QStringLiteral("时长");
    duration.category = distance.category;
    duration.value = 150.0;
    duration.minimum = 0.0;
    duration.maximum = 600.0;
    duration.step = 1.0;
    duration.unitCategory = QStringLiteral("time");
    duration.unit = QStringLiteral("min");
    grid->setProperties({distance, duration});
    properties->addWidget(grid);
}

} // namespace gallery
