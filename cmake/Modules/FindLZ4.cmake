# FindLZ4
#
# Locates the LZ4 compression library and makes it available as the
# imported target LZ4::LZ4. lz4-c ships neither a CMake package nor, in
# every distribution, a pkg-config file, so the header and library are
# looked up directly and the version is parsed out of lz4.h.
#
# Result variables: LZ4_FOUND, LZ4_VERSION, LZ4_INCLUDE_DIRS,
# LZ4_LIBRARIES. Cache variables LZ4_INCLUDE_DIR and LZ4_LIBRARY may be
# set to point at a particular install.

find_path(LZ4_INCLUDE_DIR
    NAMES lz4.h
    DOC "Directory holding lz4.h"
)
find_library(LZ4_LIBRARY
    NAMES lz4 liblz4
    DOC "The LZ4 library"
)
mark_as_advanced(LZ4_INCLUDE_DIR LZ4_LIBRARY)

# The version is three #define lines in the header, one per component.
if(LZ4_INCLUDE_DIR AND EXISTS "${LZ4_INCLUDE_DIR}/lz4.h")
    foreach(component MAJOR MINOR RELEASE)
        file(STRINGS "${LZ4_INCLUDE_DIR}/lz4.h" _lz4_line
            REGEX "^#define[ \t]+LZ4_VERSION_${component}[ \t]+[0-9]+"
        )
        string(REGEX REPLACE ".*[ \t]([0-9]+).*" "\\1"
            _lz4_${component} "${_lz4_line}"
        )
    endforeach()
    set(LZ4_VERSION "${_lz4_MAJOR}.${_lz4_MINOR}.${_lz4_RELEASE}")
    unset(_lz4_line)
    unset(_lz4_MAJOR)
    unset(_lz4_MINOR)
    unset(_lz4_RELEASE)
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(LZ4
    REQUIRED_VARS LZ4_LIBRARY LZ4_INCLUDE_DIR
    VERSION_VAR LZ4_VERSION
)

if(LZ4_FOUND)
    set(LZ4_INCLUDE_DIRS "${LZ4_INCLUDE_DIR}")
    set(LZ4_LIBRARIES "${LZ4_LIBRARY}")
    if(NOT TARGET LZ4::LZ4)
        add_library(LZ4::LZ4 UNKNOWN IMPORTED)
        set_target_properties(LZ4::LZ4 PROPERTIES
            IMPORTED_LOCATION "${LZ4_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${LZ4_INCLUDE_DIR}"
        )
    endif()
endif()
