cmake_minimum_required(VERSION 3.16)

file(GLOB_RECURSE sources RELATIVE "${SOURCE_DIR}" "${SOURCE_DIR}/*.h" "${SOURCE_DIR}/*.cpp")
# Token values and the coordinate system for original glyph paths live here.
list(FILTER sources EXCLUDE REGEX "^foundation/(FluentTokens|FluentIcons)\\.cpp$")

set(hex "[0-9A-Fa-f]")
set(spaces "[ \t\r\n]*")
set(number "[-+]?([1-9][0-9]+|[1-9]\\.[0-9]+|[1-9])")
set(pixel_setter "set(Fixed(Width|Height|Size)|Minimum(Width|Height|Size)|Maximum(Width|Height|Size)|Geometry|ContentsMargins|ViewportMargins|Spacing|HorizontalSpacing|VerticalSpacing|HandleWidth|PixelSize|PointSize)")
set(patterns
    "#${hex}${hex}${hex}"
    "QColor${spaces}\\(${spaces}([0-9]|0[xX])"
    "(QColor::fromRgbF?|qRgb|qRgba)${spaces}\\(${spaces}[0-9]"
    "Qt::(black|white|red|green|blue|gray|darkGray|lightGray|cyan|magenta|yellow)[^A-Za-z]"
    "${pixel_setter}${spaces}\\(${spaces}([0-9]+,${spaces})*${number}([,)]|${spaces}[,)])"
    "(QSizeF?|QMarginsF?|QRectF?)${spaces}\\(${spaces}([0-9]+,${spaces})*${number}([,)]|${spaces}[,)])"
)
foreach(source IN LISTS sources)
    file(READ "${SOURCE_DIR}/${source}" contents)
    foreach(pattern IN LISTS patterns)
        string(REGEX MATCH "${pattern}" match "${contents}")
        if(NOT match STREQUAL "")
            message(FATAL_ERROR "${source} uses a literal paint value: ${match}")
        endif()
    endforeach()
endforeach()
