cmake_minimum_required(VERSION 3.16)
project(
  cpp_yyjson
  VERSION 2.7.0
  LANGUAGES C CXX)

# check if the project is top-level
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
  set(CPPYYJSON_IS_TOPLEVEL_PROJECT ON)
else()
  set(CPPYYJSON_IS_TOPLEVEL_PROJECT OFF)
endif()

# options
option(CPPYYJSON_BUILD_TEST "Build ${PROJECT_NAME} tests"
       ${CPPYYJSON_IS_TOPLEVEL_PROJECT})
option(CPPYYJSON_BUILD_BENCH "Build ${PROJECT_NAME} tests and benchmarks" OFF)
option(CPPYYJSON_CHECK_CONSUMER_WARNINGS "Check warnings for a direct-include consumer of the bundled headers" OFF)
option(CPPYYJSON_BUILD_CODEGEN "Build the JSON Schema to C++ generator" OFF)
option(CPPYYJSON_USE_BUNDLED_YYJSON "Build with the bundled SIMD yyjson" ON)
option(CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION "Use the bundled field-reflection header" ON)

# Benchmarks are meant to measure the fastest available backend.
if(CPPYYJSON_BUILD_BENCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
  set(CPPYYJSON_ENABLE_AVX2_DEFAULT ON)
else()
  set(CPPYYJSON_ENABLE_AVX2_DEFAULT OFF)
endif()
option(CPPYYJSON_ENABLE_AVX2
       "Compile the bundled yyjson backend with AVX2 (requires an AVX2 CPU)"
       ${CPPYYJSON_ENABLE_AVX2_DEFAULT})

# Consumers and the bundled backend need the same configuration.
# Freestanding mode disables the default allocator that cpp-yyjson needs.
set(CPPYYJSON_READER_DEPTH_LIMIT
    ""
    CACHE STRING
          "Depth limit for reading nested arrays/objects (empty for no limit)")
set(CPPYYJSON_WRITER_DEPTH_LIMIT
    ""
    CACHE STRING
          "Depth limit for writing nested arrays/objects (empty for no limit)")
option(CPPYYJSON_DISABLE_FILE
       "Disable the file and `FILE*` read/write APIs of yyjson" OFF)
option(CPPYYJSON_DISABLE_HUGE_PAGES
       "Disable the transparent huge page advice for large blocks on Linux"
       OFF)
# An option of cpp-yyjson itself, which works with either backend.
set(CPPYYJSON_RECURSION_DEPTH_LIMIT
    ""
    CACHE STRING
          "Depth limit for reading recursive types (empty for 256, 0 for none)")

set(cppyyjson_backend_options CPPYYJSON_READER_DEPTH_LIMIT
                              CPPYYJSON_WRITER_DEPTH_LIMIT
                              CPPYYJSON_DISABLE_FILE
                              CPPYYJSON_DISABLE_HUGE_PAGES)
if(NOT CPPYYJSON_USE_BUNDLED_YYJSON)
  foreach(cppyyjson_option IN LISTS cppyyjson_backend_options)
    if(${cppyyjson_option})
      message(
        FATAL_ERROR
          "${cppyyjson_option} configures the bundled yyjson backend and "
          "requires CPPYYJSON_USE_BUNDLED_YYJSON=ON. Configure the external "
          "yyjson with the corresponding YYJSON_* option instead.")
    endif()
  endforeach()
endif()

# library
include(GNUInstallDirs)
if(CPPYYJSON_USE_BUNDLED_YYJSON)
  add_library(${PROJECT_NAME} STATIC src/yyjson_simd.c)
  target_include_directories(
    ${PROJECT_NAME}
    SYSTEM PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

else()
  add_library(${PROJECT_NAME} INTERFACE)
  target_compile_definitions(${PROJECT_NAME} INTERFACE CPPYYJSON_USE_BUNDLED_YYJSON=0)
  target_include_directories(
    ${PROJECT_NAME}
    SYSTEM INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                     $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
endif()
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})
target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_20)
# CMake before 3.19 rejects this property on an interface library.
if(CPPYYJSON_USE_BUNDLED_YYJSON)
  set_target_properties(${PROJECT_NAME} PROPERTIES VERSION ${PROJECT_VERSION})
endif()

target_compile_options(
  ${PROJECT_NAME} INTERFACE $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/Zc:preprocessor>)

# The AVX2 paths of the bundled backend are selected by `__AVX2__` at compile
# time, so the flag must reach `src/yyjson_simd.c` itself.
if(CPPYYJSON_USE_BUNDLED_YYJSON AND CPPYYJSON_ENABLE_AVX2)
  if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /arch:AVX2)
  else()
    target_compile_options(${PROJECT_NAME} PRIVATE -mavx2)
  endif()
endif()

# File support changes declarations in the header. The direct reader
# also enforces the depth limit that the header sees.
if(CPPYYJSON_USE_BUNDLED_YYJSON)
  if(CPPYYJSON_READER_DEPTH_LIMIT)
    target_compile_definitions(
      ${PROJECT_NAME}
      PUBLIC YYJSON_SIMD_READER_DEPTH_LIMIT=${CPPYYJSON_READER_DEPTH_LIMIT})
  endif()
  if(CPPYYJSON_WRITER_DEPTH_LIMIT)
    target_compile_definitions(
      ${PROJECT_NAME}
      PUBLIC YYJSON_SIMD_WRITER_DEPTH_LIMIT=${CPPYYJSON_WRITER_DEPTH_LIMIT})
  endif()
  if(CPPYYJSON_DISABLE_FILE)
    target_compile_definitions(${PROJECT_NAME} PUBLIC YYJSON_SIMD_DISABLE_FILE=1)
  endif()
  # Only the default allocator in `src/yyjson_simd.c` reads this one.
  if(CPPYYJSON_DISABLE_HUGE_PAGES)
    target_compile_definitions(${PROJECT_NAME}
                               PRIVATE YYJSON_SIMD_DISABLE_HUGE_PAGES=1)
  endif()
endif()
# Every translation unit must see the same limit.
if(NOT CPPYYJSON_RECURSION_DEPTH_LIMIT STREQUAL "")
  target_compile_definitions(
    ${PROJECT_NAME}
    INTERFACE CPPYYJSON_RECURSION_DEPTH_LIMIT=${CPPYYJSON_RECURSION_DEPTH_LIMIT})
endif()

# The target name and the LTO support are recorded here, because the body of a function runs in
# the scope of its caller. `${PROJECT_NAME}` in the body names the project of the consumer, and
# `check_ipo_supported` reads variables that CMake sets only in the directory where a language is
# enabled. A consumer whose `project()` call omits `C` would otherwise get "CMake doesn't support
# IPO for current C compiler", although this directory enables `C` for the bundled backend.
set(CPPYYJSON_TARGET_NAME
    ${PROJECT_NAME}
    CACHE INTERNAL "The library target of cpp-yyjson")

if(CPPYYJSON_USE_BUNDLED_YYJSON)
  set(cppyyjson_lto_languages C CXX)
else()
  set(cppyyjson_lto_languages CXX)
endif()
if(NOT DEFINED CPPYYJSON_LTO_LANGUAGES OR NOT CPPYYJSON_LTO_LANGUAGES STREQUAL
                                          "${cppyyjson_lto_languages}")
  include(CheckIPOSupported)
  check_ipo_supported(RESULT cppyyjson_lto_supported OUTPUT cppyyjson_lto_error
                      LANGUAGES ${cppyyjson_lto_languages})
  set(CPPYYJSON_LTO_SUPPORTED
      ${cppyyjson_lto_supported}
      CACHE INTERNAL "Whether LTO is available")
  set(CPPYYJSON_LTO_ERROR
      "${cppyyjson_lto_error}"
      CACHE INTERNAL "Why LTO is not available")
  set(CPPYYJSON_LTO_LANGUAGES
      "${cppyyjson_lto_languages}"
      CACHE INTERNAL "The languages that the LTO check covered")
endif()

# The LTO archive of the backend holds bitcode only, and a target that does not use LTO cannot
# link it. `-ffat-lto-objects` keeps the machine code beside the bitcode, so the same archive
# serves both kinds of consumer.
if(CPPYYJSON_USE_BUNDLED_YYJSON AND CPPYYJSON_LTO_SUPPORTED)
  include(CheckCCompilerFlag)
  check_c_compiler_flag(-ffat-lto-objects CPPYYJSON_HAS_FAT_LTO_OBJECTS)
endif()

# CMake maps IPO to `-flto=thin` for Clang, and full LTO measures faster here, so the
# option is repeated with `-flto=full`, which the driver takes because it comes last. A
# Clang that takes no LTO mode keeps the plain `-flto` that CMake gives it.
set(cppyyjson_full_lto_languages "")
if(CPPYYJSON_LTO_SUPPORTED)
  foreach(cppyyjson_lang IN LISTS CPPYYJSON_LTO_LANGUAGES)
    if(NOT CMAKE_${cppyyjson_lang}_COMPILER_ID MATCHES "Clang"
       OR NOT CMAKE_${cppyyjson_lang}_COMPILE_OPTIONS_IPO STREQUAL "-flto=thin")
      continue()
    endif()
    # A bitcode object alone stops a linker that reads no plugin.
    set(CMAKE_REQUIRED_LINK_OPTIONS -flto=full)
    if(cppyyjson_lang STREQUAL "C")
      include(CheckCCompilerFlag)
      check_c_compiler_flag(-flto=full CPPYYJSON_HAS_FULL_LTO_C)
      set(cppyyjson_has_full_lto ${CPPYYJSON_HAS_FULL_LTO_C})
    else()
      include(CheckCXXCompilerFlag)
      check_cxx_compiler_flag(-flto=full CPPYYJSON_HAS_FULL_LTO_CXX)
      set(cppyyjson_has_full_lto ${CPPYYJSON_HAS_FULL_LTO_CXX})
    endif()
    unset(CMAKE_REQUIRED_LINK_OPTIONS)
    if(cppyyjson_has_full_lto)
      list(APPEND cppyyjson_full_lto_languages ${cppyyjson_lang})
    endif()
  endforeach()
endif()
set(CPPYYJSON_FULL_LTO_LANGUAGES
    "${cppyyjson_full_lto_languages}"
    CACHE INTERNAL "The languages that take full LTO in place of ThinLTO")

function(cpp_yyjson_enable_lto target)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "Target '${target}' does not exist")
  endif()

  if(NOT CPPYYJSON_LTO_SUPPORTED)
    message(WARNING "LTO is not supported: ${CPPYYJSON_LTO_ERROR}")
    return()
  endif()

  set(lto_targets ${target})
  if(CPPYYJSON_USE_BUNDLED_YYJSON)
    list(APPEND lto_targets ${CPPYYJSON_TARGET_NAME})
  endif()
  foreach(lto_target ${lto_targets})
    set_property(TARGET ${lto_target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    set_property(TARGET ${lto_target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO TRUE)
    foreach(lang IN LISTS CPPYYJSON_FULL_LTO_LANGUAGES)
      target_compile_options(
        ${lto_target}
        PRIVATE
        "$<$<AND:$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>,$<COMPILE_LANGUAGE:${lang}>>:-flto=full>"
      )
    endforeach()
  endforeach()

  if(CPPYYJSON_HAS_FAT_LTO_OBJECTS)
    target_compile_options(
      ${CPPYYJSON_TARGET_NAME}
      PRIVATE $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>:-ffat-lto-objects>)
  endif()

  # CMake does not put the IPO options on the link line of every language. A compiler such as `nvcc`
  # gives the link to the host compiler, and that rule passes no compile option to it, so the
  # bitcode objects reach a linker that cannot read them. Give each linker language the options that
  # its own link driver takes. The options repeat on a language that already carries them, and a
  # compiler takes the same option twice.
  if(NOT CMAKE_VERSION VERSION_LESS 3.18)
    get_property(cppyyjson_languages GLOBAL PROPERTY ENABLED_LANGUAGES)
    foreach(lang IN LISTS cppyyjson_languages)
      set(cppyyjson_ipo_options "")
      if(CMAKE_${lang}_LINK_EXECUTABLE MATCHES "HOST_LINK_LAUNCHER")
        # The host compiler links. The C++ options fit only when it is the C++ compiler itself.
        if(CMAKE_${lang}_HOST_LINK_LAUNCHER STREQUAL CMAKE_CXX_COMPILER)
          set(cppyyjson_ipo_options "${CMAKE_CXX_COMPILE_OPTIONS_IPO}")
        endif()
      elseif(DEFINED CMAKE_${lang}_COMPILE_OPTIONS_IPO)
        set(cppyyjson_ipo_options "${CMAKE_${lang}_COMPILE_OPTIONS_IPO}")
      endif()
      if(cppyyjson_ipo_options)
        target_link_options(
          ${target}
          PRIVATE
          "$<$<AND:$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>,$<LINK_LANGUAGE:${lang}>>:${cppyyjson_ipo_options}>"
        )
      endif()
    endforeach()

    # The driver takes the last option, so this must follow the block above.
    foreach(lang IN LISTS CPPYYJSON_FULL_LTO_LANGUAGES)
      target_link_options(
        ${target}
        PRIVATE
        "$<$<AND:$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>,$<LINK_LANGUAGE:${lang}>>:-flto=full>"
      )
    endforeach()
  endif()
endfunction()

if(NOT CPPYYJSON_USE_BUNDLED_YYJSON)
  if(TARGET yyjson AND NOT CPPYYJSON_IS_TOPLEVEL_PROJECT)
    target_link_libraries(${PROJECT_NAME} INTERFACE yyjson)
  else()
    find_package(yyjson CONFIG REQUIRED)
    target_link_libraries(${PROJECT_NAME} INTERFACE yyjson::yyjson)
  endif()
endif()

set(CPPYYJSON_FIELD_REFLECTION_MIN_VERSION 1.2.0)
if(NOT CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION)
  if(TARGET field_reflection::field_reflection AND NOT CPPYYJSON_IS_TOPLEVEL_PROJECT)
    include(cmake/cpp_yyjson_field_reflection.cmake)
    cpp_yyjson_old_field_reflection(${CPPYYJSON_FIELD_REFLECTION_MIN_VERSION} cppyyjson_old_version)
    if(cppyyjson_old_version)
      message(FATAL_ERROR "cpp-yyjson requires field-reflection ${CPPYYJSON_FIELD_REFLECTION_MIN_VERSION} or later, "
                          "but the existing target is ${cppyyjson_old_version}.")
    endif()
  else()
    find_package(field_reflection ${CPPYYJSON_FIELD_REFLECTION_MIN_VERSION} CONFIG REQUIRED)
  endif()
  target_compile_definitions(${PROJECT_NAME} INTERFACE CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=0)
  target_link_libraries(${PROJECT_NAME} INTERFACE field_reflection::field_reflection)
endif()

if(CPPYYJSON_CHECK_CONSUMER_WARNINGS)
  if(MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" OR NOT CPPYYJSON_USE_BUNDLED_YYJSON)
    message(FATAL_ERROR "CPPYYJSON_CHECK_CONSUMER_WARNINGS requires GCC or Clang with the bundled yyjson")
  endif()
  add_library(consumer_warnings OBJECT test/consumer_warnings.cpp)
  target_include_directories(consumer_warnings PRIVATE include)
  target_compile_definitions(consumer_warnings PRIVATE $<TARGET_PROPERTY:${PROJECT_NAME},INTERFACE_COMPILE_DEFINITIONS>)
  if(NOT CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION)
    target_link_libraries(consumer_warnings PRIVATE field_reflection::field_reflection)
  endif()
  target_compile_features(consumer_warnings PRIVATE cxx_std_20)
  set_target_properties(consumer_warnings PROPERTIES CXX_EXTENSIONS OFF CXX_STANDARD_REQUIRED ON)
  target_compile_options(consumer_warnings PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

# install
if(CPPYYJSON_IS_TOPLEVEL_PROJECT)
  install(
    TARGETS ${PROJECT_NAME}
    EXPORT ${PROJECT_NAME}_Targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

  install(
    EXPORT ${PROJECT_NAME}_Targets
    FILE ${PROJECT_NAME}Targets.cmake
    NAMESPACE ${PROJECT_NAME}::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME})

  include(CMakePackageConfigHelpers)
  write_basic_package_version_file(
    ${PROJECT_NAME}ConfigVersion.cmake COMPATIBILITY SameMajorVersion
                                                     ARCH_INDEPENDENT)
  configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in"
    "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME})

  # install config files
  install(FILES "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
                "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
                "${PROJECT_SOURCE_DIR}/cmake/cpp_yyjson_codegen.cmake"
                "${PROJECT_SOURCE_DIR}/cmake/cpp_yyjson_field_reflection.cmake"
          DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME})

  # install header files
  install(FILES ${PROJECT_SOURCE_DIR}/include/cpp_yyjson.hpp
                ${PROJECT_SOURCE_DIR}/include/cpp_yyjson_schema.hpp
          DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  if(CPPYYJSON_USE_BUNDLED_YYJSON)
    install(FILES ${PROJECT_SOURCE_DIR}/include/yyjson_simd.h
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  endif()
  if(CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION)
    install(FILES ${PROJECT_SOURCE_DIR}/include/cpp_yyjson/field_reflection.hpp
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/cpp_yyjson)
  endif()
endif()

include(cmake/cpp_yyjson_codegen.cmake)
if(CPPYYJSON_BUILD_CODEGEN)
  add_subdirectory(tools/codegen)
endif()

# test and benchmark
if(CPPYYJSON_BUILD_TEST OR CPPYYJSON_BUILD_BENCH)
  enable_testing()
  add_subdirectory(test)
endif()
