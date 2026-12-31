# Check that each installed header file of librcsc can be compiled alone
# (e.g. no header file that it includes is missing in the installation).
#
# This project is built by the "installed_headers" test of librcsc. It can
# also check librcsc installed by Autotools, e.g. in ~/.local:
#
#   cmake -S test/installed_headers -B /tmp/check-headers -DLIBRCSC_PREFIX=$HOME/.local
#   cmake --build /tmp/check-headers -- -k
#
# A source file that includes only one header file is generated for each
# installed header file (PREFIX/include/rcsc/**/*.h), and all of them are
# compiled with C++20 and only PREFIX/include as the include directory of
# librcsc.
#
# The configuration fails if an installed header file includes a Boost header
# (#include <boost/...>): the programs using librcsc must not need Boost unless
# they use it themselves. Compiling the header files does not show it, if Boost
# is in the standard include directories.
# (docs/plan/2026-12-31-00_tcp-posix.md 4.1, 6.1)

cmake_minimum_required(VERSION 3.16)
project(librcsc_installed_headers LANGUAGES CXX)

set(LIBRCSC_PREFIX "" CACHE PATH "The installation directory of librcsc")
if(NOT LIBRCSC_PREFIX)
  message(FATAL_ERROR "Give the installation directory of librcsc by -DLIBRCSC_PREFIX=DIR")
endif()

set(include_dir "${LIBRCSC_PREFIX}/include")
file(GLOB_RECURSE headers RELATIVE "${include_dir}" "${include_dir}/rcsc/*.h")
if(NOT headers)
  message(FATAL_ERROR "No header file of librcsc is found in ${include_dir}/rcsc")
endif()
list(SORT headers)
list(LENGTH headers num_headers)
message(STATUS "Checking ${num_headers} header files in ${include_dir}/rcsc")

# no installed header file includes a Boost header
set(headers_with_boost)
foreach(header IN LISTS headers)
  file(STRINGS "${include_dir}/${header}" boost_includes
    REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]boost/")
  if(boost_includes)
    list(APPEND headers_with_boost "${header}")
  endif()
endforeach()
if(headers_with_boost)
  list(JOIN headers_with_boost "\n  " headers_with_boost_text)
  message(FATAL_ERROR "The installed header files must not include the Boost headers:\n  ${headers_with_boost_text}")
endif()

set(sources)
foreach(header IN LISTS headers)
  string(MAKE_C_IDENTIFIER "${header}" name)
  set(source "${CMAKE_CURRENT_BINARY_DIR}/src/${name}.cpp")
  set(content "#include <${header}>\n")
  # rewrite the file only when the content changes (to avoid rebuilding)
  set(old_content)
  if(EXISTS "${source}")
    file(READ "${source}" old_content)
  endif()
  if(NOT old_content STREQUAL content)
    file(WRITE "${source}" "${content}")
  endif()
  list(APPEND sources "${source}")
endforeach()

add_library(check_headers OBJECT ${sources})
target_include_directories(check_headers PRIVATE "${include_dir}")
set_target_properties(check_headers PROPERTIES
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF
  )
target_compile_options(check_headers PRIVATE
  "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-W;-Wall>"
  )
