#pragma once

#include "ControlPainting.h"

namespace vizkit { namespace fluent { namespace detail {

inline C statusInk(FluentStatus status)
{
    switch (status) {
    case FluentStatus::Neutral: return C::NeutralForeground2;
    case FluentStatus::Brand: return C::BrandForeground1;
    case FluentStatus::Success: return C::SuccessForeground;
    case FluentStatus::Warning: return C::WarningForeground;
    case FluentStatus::Danger: return C::DangerForeground;
    case FluentStatus::Severe: return C::SevereForeground;
    }
    return C::NeutralForeground2;
}

inline C statusTint(FluentStatus status)
{
    switch (status) {
    case FluentStatus::Neutral: return C::NeutralBackground3;
    case FluentStatus::Brand: return C::BrandSubtleBackground;
    case FluentStatus::Success: return C::SuccessBackground;
    case FluentStatus::Warning: return C::WarningBackground;
    case FluentStatus::Danger: return C::DangerBackground;
    case FluentStatus::Severe: return C::SevereBackground;
    }
    return C::NeutralBackground3;
}

inline C statusStroke(FluentStatus status)
{
    switch (status) {
    case FluentStatus::Neutral: return C::NeutralStroke1;
    case FluentStatus::Brand: return C::BrandStroke1;
    case FluentStatus::Success: return C::SuccessStroke;
    case FluentStatus::Warning: return C::WarningStroke;
    case FluentStatus::Danger: return C::DangerStroke;
    case FluentStatus::Severe: return C::SevereStroke;
    }
    return C::NeutralStroke1;
}

}}} // namespace vizkit::fluent::detail
