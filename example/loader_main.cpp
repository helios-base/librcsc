// -*-c++-*-

/*!
  \file loader_main.cpp
  \brief an example of the rcg parser: read a game log through a stream, and print the play modes.

  usage: test_loader <GameLogFile>
*/

#include <rcsc/gz/gzfstream.h>
#include <rcsc/rcg/handler.h>
#include <rcsc/rcg/parser.h>
#include <rcsc/rcg/types.h>
#include <rcsc/types.h>

#include <iostream>
#include <string>
#include <vector>

namespace {

/*!
  \class PlayModePrinter
  \brief an example of the rcg data handler.
  It prints the play modes with the game time, and counts the show records.
*/
class PlayModePrinter
    : public rcsc::rcg::Handler {
private:
    int M_show_count = 0; //!< the number of the show records

public:

    bool handleEOF() override
      {
          std::cout << M_show_count << " show records" << std::endl;
          return true;
      }

    bool handleShow( const rcsc::rcg::ShowInfoT & ) override
      {
          ++M_show_count;
          return true;
      }

    bool handleMsg( const int,
                    const int,
                    const std::string & ) override
      {
          return true;
      }

    bool handleDraw( const int,
                     const rcsc::rcg::drawinfo_t & ) override
      {
          return true;
      }

    bool handlePlayMode( const int time,
                         const rcsc::PlayMode pm ) override
      {
          static const char * const playmode_names[] = PLAYMODE_STRINGS;

          const int index = static_cast< int >( pm );
          std::cout << time << ' ';
          if ( 0 <= index && index < static_cast< int >( rcsc::PM_MAX ) )
          {
              std::cout << playmode_names[index];
          }
          else
          {
              std::cout << "(unknown play mode " << index << ')';
          }
          std::cout << '\n';
          return true;
      }

    bool handleTeam( const int,
                     const rcsc::rcg::TeamT &,
                     const rcsc::rcg::TeamT & ) override
      {
          return true;
      }

    bool handleServerParam( const rcsc::rcg::ServerParamT & ) override
      {
          return true;
      }

    bool handlePlayerParam( const rcsc::rcg::PlayerParamT & ) override
      {
          return true;
      }

    bool handlePlayerType( const rcsc::rcg::PlayerTypeT & ) override
      {
          return true;
      }

    bool handleTeamGraphic( const char,
                            const int,
                            const int,
                            const std::vector< std::string > & ) override
      {
          return true;
      }
};

}

int
main( int argc, char ** argv )
{
    if ( argc < 2 )
    {
        std::cerr << "usage: " << argv[0] << " <GameLogFile>" << std::endl;
        return 1;
    }

    // rcsc::gzifstream reads both a gzip file and a plain file.
    rcsc::gzifstream fin( argv[1] );
    if ( ! fin.is_open() )
    {
        std::cerr << argv[1] << ": failed to open" << std::endl;
        return 1;
    }

    // create the parser for the version of the game log.
    // the header of the game log is read from the stream.
    const rcsc::rcg::Parser::Ptr parser = rcsc::rcg::Parser::create( fin );
    if ( ! parser )
    {
        std::cerr << argv[1] << ": not a supported game log" << std::endl;
        return 1;
    }

    // parse the rest of the stream.
    PlayModePrinter printer;
    if ( ! parser->parse( fin, printer ) )
    {
        std::cerr << argv[1] << ": failed to parse" << std::endl;
        return 1;
    }

    return 0;
}
