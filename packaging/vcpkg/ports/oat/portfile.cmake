if(VCPKG_TARGET_IS_WINDOWS AND "posix" IN_LIST FEATURES)
  message(FATAL_ERROR "oat[posix] is unavailable on Windows; use oat[sdl3]")
endif()

vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

# Inside an oat checkout this port builds that tree; copied anywhere else it
# builds the release tag given as REF below.
get_filename_component(oat_checkout "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
if(EXISTS "${oat_checkout}/include/oat/oat.h")
  set(SOURCE_PATH "${oat_checkout}")
else()
  vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO oat-im/oat
    REF v0.2.4
    SHA512 6309fd8b155da0ddc5252cf4481fde934d22f5f9d7c0a341d527fd47843b2746698bfa537950eb5642bde0d129f67216474fd18684daa7ae2367329f17c4bcb3
    HEAD_REF main)
endif()

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
  FEATURES
    sdl3 OAT_BUILD_OS
    posix OAT_BUILD_POSIX
    tui OAT_BUILD_TUI
    math OAT_BUILD_MATH)

vcpkg_cmake_configure(
  SOURCE_PATH "${SOURCE_PATH}"
  OPTIONS
    ${FEATURE_OPTIONS}
    -DOAT_BUILD_NET=OFF
    -DOAT_BUILD_TESTS=OFF
    -DOAT_BUILD_EXAMPLES=OFF
    -DOAT_BUILD_BENCH=OFF
    -DOAT_INSTALL=ON)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH lib/cmake/oat)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
