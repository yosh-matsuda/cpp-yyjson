vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO yosh-matsuda/cpp-yyjson
    REF e617abd16d10ba58114e2e4c0474214d9e2fe64e
    SHA512 fa78dc79110c7173373842a465716dafbfe1e6f01753af28aa3f99b13dcb8e102f76abe028bc8774fc10c404c7bfe195e5d14542d4b84033f9b01fc4f0b6c12b
    HEAD_REF main
)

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
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/LICENSE-xjb")
