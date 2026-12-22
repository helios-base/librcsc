// -*-c++-*-

/*!
  \file gzifstream_main.cpp
  \brief an example of rcsc::gzifstream: print the lines of a gzip file (or a plain file).

  usage: test_gzifstream <InputFile>
*/

#include <rcsc/gz/gzfstream.h>

#include <iostream>
#include <string>

int
main( int argc, char ** argv )
{
    if ( argc < 2 )
    {
        std::cerr << "usage: " << argv[0] << " <InputFile>" << std::endl;
        return 1;
    }

    rcsc::gzifstream zin( argv[1] );
    if ( ! zin.is_open() )
    {
        std::cerr << argv[1] << ": failed to open" << std::endl;
        return 1;
    }

    int count = 0;
    std::string line;
    while ( std::getline( zin, line ) )
    {
        std::cout << line << '\n';
        ++count;
    }

    // the loop ends at the end of the file, or by an error.
    if ( zin.bad() )
    {
        std::cerr << argv[1] << ": failed to read" << std::endl;
        return 1;
    }

    std::cerr << count << " lines" << std::endl;
    return 0;
}
