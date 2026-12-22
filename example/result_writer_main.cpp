// -*-c++-*-

/*!
  \file result_writer_main.cpp
  \brief an example of the rcg parser: read a game log into memory, and print the result of the game.

  usage: test_result_writer <GameLogFile>
*/

#include "result_writer.h"

#include <rcsc/gz/gzread_file.h>
#include <rcsc/rcg/parser.h>

#include <iostream>
#include <string>

int
main( int argc, char ** argv )
{
    if ( argc < 2 )
    {
        std::cerr << "usage: " << argv[0] << " <GameLogFile>" << std::endl;
        return 1;
    }

    // read the whole game log into memory. a gzip file is also read.
    std::string data;
    if ( ! rcsc::gzread_file( argv[1], &data ) )
    {
        return 1;
    }

    // create the parser for the version of the game log.
    const rcsc::rcg::Parser::Ptr parser = rcsc::rcg::Parser::create( data.data(), data.size() );
    if ( ! parser )
    {
        std::cerr << argv[1] << ": not a supported game log" << std::endl;
        return 1;
    }

    // parse the data in memory. this is faster than parsing a stream.
    ResultWriter writer;
    if ( ! parser->parse( data.data(), data.size(), writer ) )
    {
        std::cerr << argv[1] << ": failed to parse" << std::endl;
        return 1;
    }

    return 0;
}
