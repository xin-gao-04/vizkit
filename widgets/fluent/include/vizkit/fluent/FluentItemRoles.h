#pragma once

#include <QtCore/Qt>

namespace vizkit { namespace fluent {

// Optional model data shared by collection and picker controls.
enum FluentItemRole {
    SecondaryTextRole = Qt::UserRole + 100,
    IconNameRole,
    GroupRole,
    AsideTextRole,
    CountRole,
    AvatarTextRole,
    LoadingRole,
    CellKindRole,
    CellValueRole,
    StatusRole,
    SortValueRole
};

enum class FluentCellKind { Text, Number, Avatar, Status, RelativeTime, Progress };

}} // namespace vizkit::fluent
