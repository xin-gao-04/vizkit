#pragma once

#include <QByteArray>

namespace vizkit { namespace examples {

inline void useOffscreenPlatform()
{
#ifdef Q_OS_WIN
    // Qt 5.12's offscreen plugin uses FreeType instead of the Windows font database.
    const QByteArray systemRoot = qgetenv("SystemRoot");
    if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR") && !systemRoot.isEmpty())
        qputenv("QT_QPA_FONTDIR", systemRoot + "/Fonts");
#endif
    qputenv("QT_QPA_PLATFORM", "offscreen");
}

}} // namespace vizkit::examples
