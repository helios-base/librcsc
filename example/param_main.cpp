// -*-c++-*-

/*!
  \file param_main.cpp
  \brief an example of rcsc::ParamMap: read the options from the config files and the command line.

  usage: test_param [options]

  test.conf and test.ini in the current directory are read if they exist,
  and then the command line. A later value overwrites the earlier one,
  except the option of std::vector< std::string >, to which every value is appended.
*/

#include <rcsc/param/param_map.h>
#include <rcsc/param/cmd_line_parser.h>
#include <rcsc/param/conf_file_parser.h>
#include <rcsc/param/ini_parser.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

void
print_values( const char * title,
              const rcsc::ParamMap & param_map )
{
    std::cout << "---- " << title << '\n';
    param_map.printValues( std::cout );
}

}

int
main( int argc, char ** argv )
{
    int iparam = 0;
    double dparam = 0.0;
    bool bparam = false;
    bool switch_param = false;
    std::string sparam = "default";
    std::vector< std::string > files;

    rcsc::ParamMap param_map( "Example options" );
    param_map.add()
        ( "iparam", "i", &iparam, "integer parameter" )
        ( "dparam", "d", &dparam, "double parameter" )
        ( "bparam", "b", &bparam, "boolean parameter" )
        ( "switch_param", "s", rcsc::BoolSwitch( &switch_param ), "switch parameter" )
        ( "sparam", "", &sparam, "string parameter" )
        ( "file", "f", &files, "file name. This option may be given more than once." );

    param_map.printHelp( std::cout );
    print_values( "initial values", param_map );

    // "name : value" lines
    if ( std::filesystem::exists( "test.conf" ) )
    {
        rcsc::ConfFileParser conf_parser( "test.conf" );
        if ( ! conf_parser.parse( param_map ) )
        {
            std::cerr << "test.conf: invalid config file" << std::endl;
            return 1;
        }
        print_values( "after test.conf", param_map );
    }

    // "name = value" lines in the [test] section
    if ( std::filesystem::exists( "test.ini" ) )
    {
        rcsc::IniParser ini_parser( "test.ini", "test" );
        if ( ! ini_parser.parse( param_map ) )
        {
            std::cerr << "test.ini: invalid ini file" << std::endl;
            return 1;
        }
        print_values( "after test.ini", param_map );
    }

    rcsc::CmdLineParser cmd_parser( argc, argv );
    if ( ! cmd_parser.parse( param_map ) )
    {
        std::cerr << "invalid command line argument" << std::endl;
        return 1;
    }
    print_values( "after the command line", param_map );

    return 0;
}
