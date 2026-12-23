// -*-c++-*-

/*!
  \file gzofstream_main.cpp
  \brief an example of rcsc::gzofstream: write lines to a gzip file.

  usage: test_gzofstream <OutputFile>
*/

#include <rcsc/gz/gzfstream.h>

#include <iostream>

int
main( int argc, char ** argv )
{
    if ( argc < 2 )
    {
        std::cerr << "usage: " << argv[0] << " <OutputFile>" << std::endl;
        return 1;
    }

    rcsc::gzofstream zout( argv[1] );
    if ( ! zout.is_open() )
    {
        std::cerr << argv[1] << ": failed to open" << std::endl;
        return 1;
    }

    for ( int i = 0; i < 8000; ++i )
    {
        zout << i << ": 0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ\n";
    }

    // close() flushes the compressed data. the failbit is set if it fails.
    zout.close();
    if ( zout.fail() )
    {
        std::cerr << argv[1] << ": failed to write" << std::endl;
        return 1;
    }

    return 0;
}
