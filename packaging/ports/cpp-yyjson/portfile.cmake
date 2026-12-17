vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO yosh-matsuda/cpp-yyjson
    REF "v${VERSION}"
    SHA512 1a37b5f4c79783aebfa527ceb90aa911ea9ff213ea72862e66a94ebab44fb5739550d4a4c9f57342a4f5b874fda26e25d0820f3e7831a39db50483f8b1df98c0
    HEAD_REF main
)

# The SIMD fork uses yyjson_simd_ and unsafe_yyjson_simd_ symbols instead of upstream yyjson names.
# Keep its headers under this port's include path so both libraries can share a translation unit.
vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DCPPYYJSON_BUILD_TEST=OFF
        -DCPPYYJSON_USE_BUNDLED_YYJSON=ON
        -DCMAKE_INSTALL_INCLUDEDIR=include/${PORT}
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME cpp_yyjson CONFIG_PATH lib/cmake/cpp_yyjson)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(
    FILE_LIST
        "${SOURCE_PATH}/LICENSE"
        "${SOURCE_PATH}/LICENSE-xjb"
        "${SOURCE_PATH}/include/yyjson_simd.h"
        "${SOURCE_PATH}/include/field_reflection.hpp"
)
