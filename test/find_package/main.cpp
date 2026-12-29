// A program that uses the installed librcsc, built and run by the
// "find_package" test. It includes some of the main header files, calls
// functions of the library, and checks the library file that it loads and the
// version of the library.

// CMakeLists.txt of this test does not give the C++ standard, so librcsc::rcsc
// must require C++20 (docs/plan/2026-12-16-00_cxx20-migration.md S12).
static_assert( 202002L <= __cplusplus,
               "librcsc::rcsc must require C++20" );

#include <rcsc/player/world_model.h>
#include <rcsc/time/time_stamp.h>
#include <rcsc/geom/vector_2d.h>
#include <rcsc/version.h>

#include <cstring>
#include <iostream>

#ifdef LIBRCSC_EXPECTED_LIBRARY
#include <dlfcn.h>
#include <filesystem>
#include <system_error>
#endif

// the version of the header files
// (docs/plan/2026-12-24-00_version-check.md S2, S11)
#ifdef LIBRCSC_EXPECTED_VERSION_NUMBER
#if RCSC_VERSION_NUMBER != LIBRCSC_EXPECTED_VERSION_NUMBER
#error "unexpected RCSC_VERSION_NUMBER"
#endif
#endif

#ifdef LIBRCSC_EXPECTED_LIBRARY
namespace {

/*!
  \brief check that the program loads the library file found by
  find_package() (LIBRCSC_EXPECTED_LIBRARY), not another librcsc of any
  version, e.g. one in LD_LIBRARY_PATH, or in a system directory because of a
  wrong recorded library path. (Issue #161,
  docs/plan/2026-12-28-00_maintenance.md S3)
  \return true if the loaded file is the expected one
 */
bool
check_loaded_library()
{
    // The string returned by rcsc::version() is in the loaded library. The
    // address of the function is not used, because it may be that of the PLT
    // entry in the program (a non-PIE program).
    Dl_info info;
    if ( dladdr( rcsc::version(), &info ) == 0
         || ! info.dli_fname )
    {
        std::cerr << "dladdr() cannot find the library file of rcsc::version()" << std::endl;
        return false;
    }

    std::error_code ec;
    const std::filesystem::path loaded = std::filesystem::canonical( info.dli_fname, ec );
    if ( ec )
    {
        std::cerr << info.dli_fname << ": " << ec.message() << std::endl;
        return false;
    }
    const std::filesystem::path expected = std::filesystem::canonical( LIBRCSC_EXPECTED_LIBRARY, ec );
    if ( ec )
    {
        std::cerr << LIBRCSC_EXPECTED_LIBRARY << ": " << ec.message() << std::endl;
        return false;
    }

    if ( loaded != expected )
    {
        std::cerr << "the program loads " << info.dli_fname
                  << ", not the library found by find_package(): " << LIBRCSC_EXPECTED_LIBRARY
                  << std::endl;
        return false;
    }

    std::cout << "loaded library: " << loaded.string() << std::endl;
    return true;
}

}
#endif

int
main()
{
    rcsc::WorldModel wm;
    const rcsc::Vector2D v( 3.0, 4.0 );

    std::cout << "librcsc " << rcsc::version()
              << " time=" << wm.time()
              << " |(3,4)|=" << v.r() << std::endl;

#ifdef LIBRCSC_EXPECTED_LIBRARY
    if ( ! check_loaded_library() )
    {
        return 1;
    }
#endif

    // the header files and the library are those of the same version
    // (docs/plan/2026-12-28-00_maintenance.md S17)
    if ( ! rcsc::check_library_version() )
    {
        std::cerr << "the version of the library " << rcsc::version()
                  << " differs from that of the header files " << RCSC_VERSION_STRING << std::endl;
        return 1;
    }

#ifdef LIBRCSC_EXPECTED_VERSION
    if ( std::strcmp( rcsc::version(), LIBRCSC_EXPECTED_VERSION ) != 0 )
    {
        std::cerr << "unexpected version: " << rcsc::version()
                  << " (expected " << LIBRCSC_EXPECTED_VERSION << ")" << std::endl;
        return 1;
    }
#endif

    return 0;
}
