#include "GalleryPages.h"
#include <vizkit/fluent/Fluent.h>

#include <QVBoxLayout>

namespace gallery {
namespace {

using namespace vizkit::fluent;

FluentPropertyDescriptor property(const char* id, const char* name, const char* category, const QVariant& value)
{
    FluentPropertyDescriptor result;
    result.id = QString::fromLatin1(id);
    result.displayName = QString::fromUtf8(name);
    result.category = QString::fromLatin1(category);
    result.value = value;
    return result;
}

QString displayValue(const QVariant& value)
{
    switch (value.userType()) {
    case QMetaType::QVariantList: {
        QStringList parts;
        for (const auto& entry : value.toList())
            parts.append(displayValue(entry));
        return parts.join(QStringLiteral(" / "));
    }
    case QMetaType::QColor: return value.value<QColor>().name();
    case QMetaType::QPointF: return QStringLiteral("(%1, %2)").arg(value.toPointF().x()).arg(value.toPointF().y());
    default: return value.toString();
    }
}

} // namespace

void propertyGrids(QVBoxLayout* page)
{
    using namespace vizkit::fluent;
    auto* body = samplePanel(page, QStringLiteral("场景对象属性"),
        QStringLiteral("按属性名或类别名筛选，点击类别旁的箭头可折叠，拖动表头分隔线可调整列宽。"));
    auto* multiple = new FluentCheckBox(QStringLiteral("同时编辑第二个对象"));
    body->addWidget(multiple);
    auto* grid = new FluentPropertyGrid;
    grid->setAccessibleName(QStringLiteral("场景对象属性"));
    grid->setSearchPlaceholderText(QStringLiteral("搜索属性或类别"));
    grid->setColumnTitles(QStringLiteral("属性"), QStringLiteral("值"));
    grid->setMinimumHeight(390);
    body->addWidget(grid);

    auto speed = property("speed", "移动速度", "Camera", 2.5);
    speed.minimum = 0.0;
    speed.maximum = 20.0;
    speed.step = 0.25;
    speed.description = QStringLiteral("每秒移动的距离，范围为 0 到 20。");
    auto mode = property("mode", "投影方式", "Camera", QStringLiteral("perspective"));
    mode.options = {{QStringLiteral("透视"), QStringLiteral("perspective")},
                    {QStringLiteral("正交"), QStringLiteral("orthographic")}};
    auto order = property("order", "层级顺序", "Layer", 2);
    order.readOnly = true;
    order.description = QStringLiteral("此值由图层顺序决定，仅供查看。");
    QVector<FluentPropertyDescriptor> primary{
        property("name", "名称", "Camera", QStringLiteral("Camera A")), speed, mode,
        property("offset", "偏移", "Camera", QPointF(16.0, 8.0)),
        property("enabled", "启用", "Light", true),
        property("tint", "颜色", "Light", QColor(QStringLiteral("#69a9ff"))), order
    };
    auto secondary = primary;
    secondary[0].value = QStringLiteral("Camera B");
    secondary[1].value = 4.0;
    secondary[3].value = QPointF(24.0, 8.0);
    secondary[4].value = false;
    secondary.removeLast();
    grid->setProperties(primary);

    auto* log = new FluentLabel(QStringLiteral("最近一次编辑会显示在这里。"));
    log->setTextStyle(FluentTextStyle::Caption1);
    log->setTone(FluentLabel::Tone::Secondary);
    body->addWidget(log);
    QObject::connect(grid, &FluentPropertyGrid::propertyEdited, log,
                     [log](const QString& id, const QVariant& before, const QVariant& after) {
        log->setText(QStringLiteral("已修改 %1    %2 → %3").arg(id, displayValue(before), displayValue(after)));
    });
    QObject::connect(multiple, &QCheckBox::toggled, grid, [grid, primary, secondary](bool checked) mutable {
        for (auto& property : primary) {
            const auto values = grid->values(property.id);
            if (!values.isEmpty())
                property.value = values.first();
        }
        if (!checked) {
            for (auto& property : secondary)
                property.value = grid->values(property.id).value(1, property.value);
        }
        if (checked)
            grid->setPropertySets({primary, secondary});
        else
            grid->setProperties(primary);
    });
}

} // namespace gallery
