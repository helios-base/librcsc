# Check that a CMake project can use the installed librcsc by
# find_package(librcsc CONFIG) and the imported target librcsc::rcsc.
#
# This project is built and run by the "find_package" test of librcsc, with
# CMAKE_PREFIX_PATH set to the installation for the tests.
#
# The program checks that it loads the library file of librcsc::rcsc, not
# another librcsc (e.g. one in LD_LIBRARY_PATH). (Issue #161,
# docs/plan/2026-12-28-00_maintenance.md S3)
#
# Optional variables:
#   EXPECTED_LIBRCSC_DIR  the directory where librcscConfig.cmake must be found
#                         (to check that no other installation is used)
#   EXPECTED_VERSION      the version that the library must report. The requests
#                         of this version and older ones must be satisfied, and
#                         that of a newer one must not.

cmake_minimum_required(VERSION 3.16)
project(librcsc_find_package_test LANGUAGES CXX)

if(EXPECTED_VERSION)
  # The version is YYYYMMDD.NN. A later version of the day and that of a later date
  # are not found. (date + 1 may not be a date in the calendar, but it is newer.)
  string(REGEX MATCH "^[0-9]+" date "${EXPECTED_VERSION}")
  math(EXPR next_date "${date} + 1")
  foreach(newer IN ITEMS ${date}.99 ${next_date} ${next_date}.01)
    find_package(librcsc ${newer} CONFIG QUIET)
    if(librcsc_FOUND)
      message(FATAL_ERROR
        "librcsc ${librcsc_VERSION} must not satisfy the request of ${newer}")
    endif()
  endforeach()
  # Only the date can be given. The version was only the year (2026) before it
  # became a date.
  find_package(librcsc ${date} CONFIG REQUIRED)
  find_package(librcsc 2026 CONFIG REQUIRED)
endif()

find_package(librcsc ${EXPECTED_VERSION} CONFIG REQUIRED)
message(STATUS "Found librcsc ${librcsc_VERSION}: ${librcsc_DIR}")

if(EXPECTED_LIBRCSC_DIR)
  get_filename_component(found_dir "${librcsc_DIR}" REALPATH)
  get_filename_component(expected_dir "${EXPECTED_LIBRCSC_DIR}" REALPATH)
  if(NOT found_dir STREQUAL expected_dir)
    message(FATAL_ERROR "librcsc is found in ${found_dir}, not in ${expected_dir}")
  endif()
endif()

add_executable(find_package_test main.cpp)
# dladdr() needs libdl before glibc 2.34
target_link_libraries(find_package_test PRIVATE librcsc::rcsc ${CMAKE_DL_LIBS})
target_compile_definitions(find_package_test PRIVATE
  LIBRCSC_EXPECTED_LIBRARY="$<TARGET_FILE:librcsc::rcsc>"
  )
if(EXPECTED_VERSION)
  string(REPLACE "." "" expected_version_number "${EXPECTED_VERSION}")
  target_compile_definitions(find_package_test PRIVATE
    LIBRCSC_EXPECTED_VERSION="${EXPECTED_VERSION}"
    LIBRCSC_EXPECTED_VERSION_NUMBER=${expected_version_number}
    )
endif()
