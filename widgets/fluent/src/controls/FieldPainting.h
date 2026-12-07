#pragma once

#include "ControlPainting.h"

#include <QPainterPath>
#include <QPalette>
#include <QLineEdit>
#include <QProxyStyle>

namespace vizkit { namespace fluent { namespace detail {

inline QColor validationStroke(FluentValidation status)
{
    switch (status) {
    case FluentValidation::Success: return color(C::SuccessForeground);
    case FluentValidation::Warning: return color(C::WarningForeground);
    case FluentValidation::Error: return color(C::DangerForeground);
    case FluentValidation::None: return QColor();
    }
    return QColor();
}

inline void paintField(QPainter& p, const QWidget& widget, bool hover, bool keyboardFocus,
                       FluentFieldAppearance appearance, FluentValidation validation, bool pressed = false)
{
    const QRectF bounds(widget.rect());
    const int radius = controlRadius();
    const bool enabled = widget.isEnabled();
    const bool focus = enabled && widget.hasFocus();
    const auto status = enabled ? validationStroke(validation) : QColor();
    QColor fill;
    if (enabled) {
        fill = color(appearance == FluentFieldAppearance::Filled ?
                     (pressed ? C::NeutralBackground3Pressed : hover && !focus ?
                      C::NeutralBackground3Hover : C::NeutralBackground3) :
                     (pressed ? C::NeutralBackground1Pressed : hover && !focus ?
                      C::NeutralBackground1Hover : C::NeutralBackground1));
    } else {
        fill = color(C::NeutralBackgroundDisabled);
    }

    QColor stroke;
    if (appearance == FluentFieldAppearance::Outline) {
        stroke = status.isValid() ? status : color(!enabled ? C::NeutralStrokeDisabled :
                                                  hover && !focus ? C::NeutralStrokeAccessible : C::NeutralStroke1);
    }
    Draw::roundedRect(p, bounds, radius, fill, stroke);
    const auto line = status.isValid() ? status :
                      color(focus ? C::CompoundBrandStroke :
                            enabled ? C::NeutralStrokeAccessible : C::NeutralStrokeDisabled);
    const int thickness = T::stroke(focus ? FluentStroke::Thick : FluentStroke::Thin);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(bounds, radius, radius);
    p.setClipPath(clip);
    p.fillRect(QRectF(0, bounds.height() - thickness, bounds.width(), thickness), line);
    p.restore();
    if (keyboardFocus && enabled) {
        Draw::focusRing(p, bounds, radius, tokens());
        if (status.isValid()) {
            const int inset = T::stroke(FluentStroke::Thicker);
            p.fillRect(QRectF(radius, bounds.bottom() - inset - thickness,
                              bounds.width() - 2 * radius, thickness), status);
        }
    }
}

inline QPalette editorPalette()
{
    auto palette = tokens().widgetPalette();
    palette.setColor(QPalette::Base, Qt::transparent);
    palette.setColor(QPalette::Window, Qt::transparent);
    return palette;
}

class EditorStyle final : public QProxyStyle
{
public:
    explicit EditorStyle(QLineEdit* editor) { setParent(editor); }

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option,
                       QPainter* painter, const QWidget* widget) const override
    {
        if (element != PE_PanelLineEdit && element != PE_FrameLineEdit)
            QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

inline void prepareEditor(QLineEdit* editor)
{
    editor->setFrame(false);
    editor->setAutoFillBackground(false);
    editor->setAttribute(Qt::WA_OpaquePaintEvent, false);
    editor->setStyle(new EditorStyle(editor));
    editor->setPalette(editorPalette());
}

}}} // namespace vizkit::fluent::detail
