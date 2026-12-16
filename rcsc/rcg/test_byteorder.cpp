// -*-c++-*-

/*!
  \file test_byteorder.cpp
  \brief the unit test of the byte order of the binary game log (rcg v1-v3)
*/

/*
 *Copyright:

 Copyright (C) Hidehisa AKIYAMA

 This code is free software; you can redistribute it and/or
 modify it under the terms of the GNU Lesser General Public
 License as published by the Free Software Foundation; either
 version 3 of the License, or (at your option) any later version.

 This library is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 Lesser General Public License for more details.

 You should have received a copy of the GNU Lesser General Public
 License along with this library; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

 *EndCopyright:
 */

/////////////////////////////////////////////////////////////////////

// The test of the functions in detail/byteorder.h, and of the conversions in
// util.h that read and write the values in the byte order of the network.
// The bytes in the byte order of the network are written by hand in this
// test, without the functions to be tested.
// (docs/plan/2026-12-16-00_cxx20-migration.md 4.2, S13-S15, S18)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "detail/byteorder.h"
#include "types.h"
#include "util.h"

#include <cppunit/extensions/HelperMacros.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <string>

// only to compare the results with the functions of the network API
#include <arpa/inet.h>

using namespace rcsc;
using namespace rcsc::rcg;

namespace {

using Bytes2 = std::array< std::uint8_t, 2 >;
using Bytes4 = std::array< std::uint8_t, 4 >;

/*!
  \brief make the 16-bit value whose bytes in the memory are b0 b1
*/
Int16
net16( const std::uint8_t b0,
       const std::uint8_t b1 )
{
    const Bytes2 bytes = { b0, b1 };
    Int16 value = 0;
    std::memcpy( &value, bytes.data(), sizeof( value ) );
    return value;
}

/*!
  \brief make the 32-bit value whose bytes in the memory are b0 b1 b2 b3
*/
Int32
net32( const std::uint8_t b0,
       const std::uint8_t b1,
       const std::uint8_t b2,
       const std::uint8_t b3 )
{
    const Bytes4 bytes = { b0, b1, b2, b3 };
    Int32 value = 0;
    std::memcpy( &value, bytes.data(), sizeof( value ) );
    return value;
}

/*!
  \brief the bytes of a 16-bit value in the memory
*/
template < typename T >
Bytes2
bytes16( const T value )
{
    static_assert( sizeof( T ) == 2 );
    Bytes2 bytes;
    std::memcpy( bytes.data(), &value, sizeof( value ) );
    return bytes;
}

/*!
  \brief the bytes of a 32-bit value in the memory
*/
template < typename T >
Bytes4
bytes32( const T value )
{
    static_assert( sizeof( T ) == 4 );
    Bytes4 bytes;
    std::memcpy( bytes.data(), &value, sizeof( value ) );
    return bytes;
}

/*!
  \brief the bytes as a string for the messages of the assertions, e.g. "FF FE"
*/
template < std::size_t N >
std::string
to_string( const std::array< std::uint8_t, N > & bytes )
{
    static const char * const hex = "0123456789ABCDEF";
    std::string str;
    for ( const std::uint8_t b : bytes )
    {
        if ( ! str.empty() ) str += ' ';
        str += hex[b >> 4];
        str += hex[b & 0x0F];
    }
    return str;
}

constexpr double EPS = 1.0e-6;
//! the error of a value scaled by SHOWINFO_SCALE2 (65536)
constexpr double EPS2 = 1.0 / SHOWINFO_SCALE2;

}

#define ASSERT_BYTES( expected, actual ) \
    CPPUNIT_ASSERT_EQUAL( to_string( expected ), to_string( actual ) )

/*-------------------------------------------------------------------*/
/*!

 */
class RcgByteOrderTest
    : public CppUnit::TestFixture {

    CPPUNIT_TEST_SUITE( RcgByteOrderTest );
    CPPUNIT_TEST( testByteSwap );
    CPPUNIT_TEST( testNetworkByteOrder );
    CPPUNIT_TEST( testSameAsNetworkAPI );
    CPPUNIT_TEST( testScalar16 );
    CPPUNIT_TEST( testScalar32 );
    CPPUNIT_TEST( testPosToPlayerT );
    CPPUNIT_TEST( testPosToPlayerTNegativeAngle );
    CPPUNIT_TEST( testPosToPlayerAngle );
    CPPUNIT_TEST( testPlayerToPlayerT );
    CPPUNIT_TEST( testPlayerTRoundTrip );
    CPPUNIT_TEST( testShowTime );
    CPPUNIT_TEST( testBallVelocityV3 );
    CPPUNIT_TEST_SUITE_END();

public:
    void setUp() override
      { }

    void tearDown() override
      { }

protected:
    void testByteSwap();
    void testNetworkByteOrder();
    void testSameAsNetworkAPI();
    void testScalar16();
    void testScalar32();
    void testPosToPlayerT();
    void testPosToPlayerTNegativeAngle();
    void testPosToPlayerAngle();
    void testPlayerToPlayerT();
    void testPlayerTRoundTrip();
    void testShowTime();
    void testBallVelocityV3();
};

CPPUNIT_TEST_SUITE_REGISTRATION( RcgByteOrderTest );

/*-------------------------------------------------------------------*/
/*!
  \brief byteswap16(), byteswap32()
*/
void
RcgByteOrderTest::testByteSwap()
{
    static_assert( byteswap16( 0x1234 ) == 0x3412 );
    static_assert( byteswap32( 0x12345678u ) == 0x78563412u );

    CPPUNIT_ASSERT_EQUAL( std::uint16_t( 0x3412 ), byteswap16( 0x1234 ) );
    CPPUNIT_ASSERT_EQUAL( std::uint16_t( 0xFF00 ), byteswap16( 0x00FF ) );
    CPPUNIT_ASSERT_EQUAL( std::uint16_t( 0x0000 ), byteswap16( 0x0000 ) );
    CPPUNIT_ASSERT_EQUAL( std::uint32_t( 0x78563412u ), byteswap32( 0x12345678u ) );
    CPPUNIT_ASSERT_EQUAL( std::uint32_t( 0xFF000000u ), byteswap32( 0x000000FFu ) );
    CPPUNIT_ASSERT_EQUAL( std::uint32_t( 0x00000080u ), byteswap32( 0x80000000u ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief host_to_net16() and the others: the bytes in the memory, regardless of the host
*/
void
RcgByteOrderTest::testNetworkByteOrder()
{
    static_assert( net_to_host16( host_to_net16( 0xABCD ) ) == 0xABCD );
    static_assert( net_to_host32( host_to_net32( 0xABCDEF01u ) ) == 0xABCDEF01u );

    ASSERT_BYTES( Bytes2( { 0x12, 0x34 } ), bytes16( host_to_net16( 0x1234 ) ) );
    ASSERT_BYTES( Bytes2( { 0xFF, 0xFE } ), bytes16( host_to_net16( 0xFFFE ) ) );
    ASSERT_BYTES( Bytes4( { 0x12, 0x34, 0x56, 0x78 } ), bytes32( host_to_net32( 0x12345678u ) ) );
    ASSERT_BYTES( Bytes4( { 0x80, 0x00, 0x00, 0x01 } ), bytes32( host_to_net32( 0x80000001u ) ) );

    CPPUNIT_ASSERT_EQUAL( std::uint16_t( 0x1234 ), net_to_host16( net16( 0x12, 0x34 ) ) );
    CPPUNIT_ASSERT_EQUAL( std::uint16_t( 0xFFFE ), net_to_host16( net16( 0xFF, 0xFE ) ) );
    CPPUNIT_ASSERT_EQUAL( std::uint32_t( 0x12345678u ), net_to_host32( net32( 0x12, 0x34, 0x56, 0x78 ) ) );
    CPPUNIT_ASSERT_EQUAL( std::uint32_t( 0x80000001u ), net_to_host32( net32( 0x80, 0x00, 0x00, 0x01 ) ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief the same results as htons, ntohs, htonl and ntohl
*/
void
RcgByteOrderTest::testSameAsNetworkAPI()
{
    for ( const std::uint16_t v : { 0x0000, 0x0001, 0x1234, 0x7FFF, 0x8000, 0xFFFE, 0xFFFF } )
    {
        CPPUNIT_ASSERT_EQUAL( std::uint16_t( htons( v ) ), host_to_net16( v ) );
        CPPUNIT_ASSERT_EQUAL( std::uint16_t( ntohs( v ) ), net_to_host16( v ) );
    }

    for ( const std::uint32_t v : { 0x00000000u, 0x00000001u, 0x12345678u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFEu, 0xFFFFFFFFu } )
    {
        CPPUNIT_ASSERT_EQUAL( std::uint32_t( htonl( v ) ), host_to_net32( v ) );
        CPPUNIT_ASSERT_EQUAL( std::uint32_t( ntohl( v ) ), net_to_host32( v ) );
    }
}

/*-------------------------------------------------------------------*/
/*!
  \brief the conversions of the 16-bit values in util.h (rcg v1, v2)
*/
void
RcgByteOrderTest::testScalar16()
{
    // integer
    CPPUNIT_ASSERT_EQUAL( 11, nstohi( net16( 0x00, 0x0B ) ) );
    CPPUNIT_ASSERT_EQUAL( -2, nstohi( net16( 0xFF, 0xFE ) ) );
    CPPUNIT_ASSERT_EQUAL( 32767, nstohi( net16( 0x7F, 0xFF ) ) );
    CPPUNIT_ASSERT_EQUAL( -32768, nstohi( net16( 0x80, 0x00 ) ) );
    ASSERT_BYTES( Bytes2( { 0xFF, 0xFE } ), bytes16( hitons( -2 ) ) );
    ASSERT_BYTES( Bytes2( { 0x01, 0x02 } ), bytes16( hitons( 0x0102 ) ) );

    // boolean
    CPPUNIT_ASSERT( nstohb( net16( 0x00, 0x01 ) ) );
    CPPUNIT_ASSERT( ! nstohb( net16( 0x00, 0x00 ) ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x01 } ), bytes16( hbtons( true ) ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x00 } ), bytes16( hbtons( false ) ) );

    // real number scaled by SHOWINFO_SCALE (16): -32 -> -2.0, 0x0150 (336) -> 21.0
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -2.0, nstohd( net16( 0xFF, 0xE0 ) ), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 21.0, nstohd( net16( 0x01, 0x50 ) ), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -2.0, nstohf( net16( 0xFF, 0xE0 ) ), EPS );
    ASSERT_BYTES( Bytes2( { 0xFF, 0xE0 } ), bytes16( hdtons( -2.0 ) ) );
    ASSERT_BYTES( Bytes2( { 0x01, 0x50 } ), bytes16( hdtons( 21.0 ) ) );
    ASSERT_BYTES( Bytes2( { 0xFF, 0xE0 } ), bytes16( hftons( -2.0f ) ) );

    // v1 (scaled by 16) <-> v2 (scaled by 65536): 2.0 is 0x0020 and 0x00020000
    ASSERT_BYTES( Bytes4( { 0x00, 0x02, 0x00, 0x00 } ), bytes32( nstonl( net16( 0x00, 0x20 ) ) ) );
    ASSERT_BYTES( Bytes4( { 0xFF, 0xFE, 0x00, 0x00 } ), bytes32( nstonl( net16( 0xFF, 0xE0 ) ) ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x20 } ), bytes16( nltons( net32( 0x00, 0x02, 0x00, 0x00 ) ) ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief the conversions of the 32-bit values in util.h (rcg v3)
*/
void
RcgByteOrderTest::testScalar32()
{
    // real number scaled by SHOWINFO_SCALE2 (65536): -1.5 is 0xFFFE8000
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.5, nltohd( net32( 0xFF, 0xFE, 0x80, 0x00 ) ), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 52.5, nltohd( net32( 0x00, 0x34, 0x80, 0x00 ) ), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.5, nltohf( net32( 0xFF, 0xFE, 0x80, 0x00 ) ), EPS );
    ASSERT_BYTES( Bytes4( { 0xFF, 0xFE, 0x80, 0x00 } ), bytes32( hdtonl( -1.5 ) ) );
    ASSERT_BYTES( Bytes4( { 0x00, 0x34, 0x80, 0x00 } ), bytes32( hdtonl( 52.5 ) ) );
    ASSERT_BYTES( Bytes4( { 0xFF, 0xFE, 0x80, 0x00 } ), bytes32( hftonl( -1.5f ) ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief pos_t (rcg v1, v2) -> PlayerT
*/
void
RcgByteOrderTest::testPosToPlayerT()
{
    pos_t pos;
    std::memset( &pos, 0, sizeof( pos ) );
    pos.enable = net16( 0x80, 0x01 ); // state 0x8001
    pos.side = net16( 0xFF, 0xFF ); // RIGHT (-1)
    pos.unum = net16( 0x00, 0x0B ); // 11
    pos.angle = net16( 0x00, 0x2D ); // 45 degree
    pos.x = net16( 0xFF, 0x60 ); // -160 / 16 = -10.0
    pos.y = net16( 0x00, 0x50 ); // 80 / 16 = 5.0

    PlayerT player;
    convert( pos, player );

    CPPUNIT_ASSERT_EQUAL( Int32( 0x8001 ), player.state_ );
    CPPUNIT_ASSERT_EQUAL( 'r', player.side_ );
    CPPUNIT_ASSERT_EQUAL( Int16( 11 ), player.unum_ );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 45.0, player.body_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -10.0, player.x_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 5.0, player.y_, EPS );

    pos.side = net16( 0x00, 0x01 ); // LEFT
    convert( pos, player );
    CPPUNIT_ASSERT_EQUAL( 'l', player.side_ );

    // PlayerT -> pos_t -> PlayerT
    TeamT team_l( "left", 1, 0, 0 );
    TeamT team_r( "right", 2, 0, 0 );
    ShowInfoT show;
    show.player_[0] = player;
    showinfo_t show1;
    std::memset( &show1, 0, sizeof( show1 ) );
    convert( 'a', team_l, team_r, show, show1 );
    ASSERT_BYTES( Bytes2( { 0x00, 0x2D } ), bytes16( show1.pos[11].angle ) );
    ASSERT_BYTES( Bytes2( { 0xFF, 0x60 } ), bytes16( show1.pos[11].x ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x01 } ), bytes16( show1.pos[11].side ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x0B } ), bytes16( show1.pos[11].unum ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x02 } ), bytes16( show1.team[1].score ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief pos_t (rcg v1, v2) -> PlayerT: a negative angle is a signed 16-bit value
  (docs/plan/2026-12-16-00_cxx20-migration.md 2.9, S14)
*/
void
RcgByteOrderTest::testPosToPlayerTNegativeAngle()
{
    pos_t pos;
    std::memset( &pos, 0, sizeof( pos ) );
    pos.side = net16( 0x00, 0x01 ); // LEFT
    pos.unum = net16( 0x00, 0x01 );
    pos.angle = net16( 0xFF, 0xA6 ); // -90 degree

    PlayerT player;
    convert( pos, player );

    CPPUNIT_ASSERT_DOUBLES_EQUAL( -90.0, player.body_, EPS );
}

/*-------------------------------------------------------------------*/
/*!
  \brief pos_t (rcg v1, v2, degree) <-> player_t (rcg v3, radian)
  (docs/plan/2026-12-16-00_cxx20-migration.md 2.9, S15)
*/
void
RcgByteOrderTest::testPosToPlayerAngle()
{
    for ( const int degree : { 90, -90, 45, 180, 0 } )
    {
        const std::string message = "angle " + std::to_string( degree );
        pos_t pos;
        std::memset( &pos, 0, sizeof( pos ) );
        pos.enable = net16( 0x00, 0x01 );
        pos.angle = hitons( degree );
        pos.x = net16( 0xFF, 0x60 ); // -10.0
        pos.y = net16( 0x00, 0x50 ); // 5.0

        player_t player;
        std::memset( &player, 0, sizeof( player ) );
        convert( pos, player );

        CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message,
                                              degree * std::numbers::pi / 180.0,
                                              nltohd( player.body_angle ), EPS2 );
        CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message, -10.0, nltohd( player.x ), EPS2 );
        CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message, 5.0, nltohd( player.y ), EPS2 );

        // player_t -> pos_t
        pos_t back;
        convert( LEFT, 1, player, back );
        CPPUNIT_ASSERT_EQUAL_MESSAGE( message, degree, nstohi( back.angle ) );
        CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message, -10.0, nstohd( back.x ), EPS );
        CPPUNIT_ASSERT_EQUAL_MESSAGE( message, 1, nstohi( back.unum ) );
        CPPUNIT_ASSERT_EQUAL_MESSAGE( message, int( LEFT ), nstohi( back.side ) );
    }
}

/*-------------------------------------------------------------------*/
/*!
  \brief player_t (rcg v3) -> PlayerT: the 16-bit and 32-bit values
*/
void
RcgByteOrderTest::testPlayerToPlayerT()
{
    player_t from;
    std::memset( &from, 0, sizeof( from ) );
    from.mode = net16( 0x80, 0x01 ); // state 0x8001
    from.type = net16( 0x00, 0x03 );
    from.x = net32( 0xFF, 0xFE, 0x80, 0x00 ); // -1.5
    from.y = net32( 0x00, 0x34, 0x80, 0x00 ); // 52.5
    from.body_angle = hdtonl( -std::numbers::pi / 2.0 );
    from.view_quality = net16( 0x00, 0x01 ); // high
    from.kick_count = net16( 0xFF, 0xFF ); // 65535
    from.dash_count = net16( 0x80, 0x00 ); // 32768

    PlayerT to;
    convert( RIGHT, 7, from, to );

    CPPUNIT_ASSERT_EQUAL( 'r', to.side_ );
    CPPUNIT_ASSERT_EQUAL( Int16( 7 ), to.unum_ );
    CPPUNIT_ASSERT_EQUAL( Int32( 0x8001 ), to.state_ );
    CPPUNIT_ASSERT_EQUAL( Int16( 3 ), to.type_ );
    CPPUNIT_ASSERT_EQUAL( 'h', to.view_quality_ );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.5, to.x_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 52.5, to.y_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -90.0, to.body_, 0.001 );
    CPPUNIT_ASSERT_EQUAL( UInt16( 65535 ), to.kick_count_ );
    CPPUNIT_ASSERT_EQUAL( UInt16( 32768 ), to.dash_count_ );
}

/*-------------------------------------------------------------------*/
/*!
  \brief PlayerT -> player_t (rcg v3) -> PlayerT
*/
void
RcgByteOrderTest::testPlayerTRoundTrip()
{
    PlayerT from;
    from.side_ = 'l';
    from.unum_ = 5;
    from.type_ = 2;
    from.state_ = 0x8001;
    from.x_ = -1.5f;
    from.y_ = 52.5f;
    from.vx_ = 0.25f;
    from.vy_ = -0.5f;
    from.body_ = -90.0f;
    from.neck_ = 45.0f;
    from.view_quality_ = 'h';
    from.view_width_ = 60.0f;
    from.stamina_ = 7000.0f;
    from.effort_ = 0.8f;
    from.recovery_ = 0.9f;
    from.kick_count_ = 65534; // 65535 (0xFFFF) means no command count (hasCommandCount())
    from.dash_count_ = 32768;
    from.turn_count_ = 1;

    player_t player;
    convert( from, player );
    ASSERT_BYTES( Bytes2( { 0x80, 0x01 } ), bytes16( player.mode ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x02 } ), bytes16( player.type ) );
    ASSERT_BYTES( Bytes4( { 0xFF, 0xFE, 0x80, 0x00 } ), bytes32( player.x ) );
    ASSERT_BYTES( Bytes2( { 0xFF, 0xFE } ), bytes16( player.kick_count ) );
    ASSERT_BYTES( Bytes2( { 0x80, 0x00 } ), bytes16( player.dash_count ) );
    ASSERT_BYTES( Bytes2( { 0x00, 0x01 } ), bytes16( player.view_quality ) );

    PlayerT to;
    convert( LEFT, 5, player, to );
    CPPUNIT_ASSERT_EQUAL( Int32( 0x8001 ), to.state_ );
    CPPUNIT_ASSERT_EQUAL( Int16( 2 ), to.type_ );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.5, to.x_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 52.5, to.y_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.25, to.vx_, EPS2 );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -0.5, to.vy_, EPS2 );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -90.0, to.body_, 0.001 );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 45.0, to.neck_, 0.001 );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 60.0, to.view_width_, 0.001 );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 7000.0, to.stamina_, EPS2 );
    CPPUNIT_ASSERT_EQUAL( 'h', to.view_quality_ );
    CPPUNIT_ASSERT_EQUAL( UInt16( 65534 ), to.kick_count_ );
    CPPUNIT_ASSERT_EQUAL( UInt16( 32768 ), to.dash_count_ );
    CPPUNIT_ASSERT_EQUAL( UInt16( 1 ), to.turn_count_ );
}

/*-------------------------------------------------------------------*/
/*!
  \brief the time of a show: a time more than 32767 is read as an unsigned value
*/
void
RcgByteOrderTest::testShowTime()
{
    // rcg v1, v2
    showinfo_t show1;
    std::memset( &show1, 0, sizeof( show1 ) );
    show1.time = net16( 0x80, 0x00 ); // 32768

    ShowInfoT show;
    convert( show1, show );
    CPPUNIT_ASSERT_EQUAL( 32768.0, static_cast< double >( show.time_ ) );

    // ShowInfoT -> showinfo_t
    TeamT team_l( "left", 0, 0, 0 );
    TeamT team_r( "right", 0, 0, 0 );
    showinfo_t back1;
    std::memset( &back1, 0, sizeof( back1 ) );
    convert( 'a', team_l, team_r, show, back1 );
    ASSERT_BYTES( Bytes2( { 0x80, 0x00 } ), bytes16( back1.time ) );

    // rcg v3
    short_showinfo_t2 show3;
    std::memset( &show3, 0, sizeof( show3 ) );
    show3.time = net16( 0xFF, 0xFF ); // 65535

    convert( show3, show );
    CPPUNIT_ASSERT_EQUAL( 65535.0, static_cast< double >( show.time_ ) );

    short_showinfo_t2 back3;
    std::memset( &back3, 0, sizeof( back3 ) );
    convert( show, back3 );
    ASSERT_BYTES( Bytes2( { 0xFF, 0xFF } ), bytes16( back3.time ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief the velocity of the ball in rcg v3: deltay is vy, not vx
  (docs/plan/2026-12-16-00_cxx20-migration.md S18)
*/
void
RcgByteOrderTest::testBallVelocityV3()
{
    ShowInfoT show;
    show.ball_.x_ = -1.5f;
    show.ball_.y_ = 52.5f;
    show.ball_.vx_ = 0.25f;
    show.ball_.vy_ = -0.5f;

    short_showinfo_t2 short_show;
    std::memset( &short_show, 0, sizeof( short_show ) );
    convert( show, short_show );
    ASSERT_BYTES( Bytes4( { 0x00, 0x00, 0x40, 0x00 } ), bytes32( short_show.ball.deltax ) );
    ASSERT_BYTES( Bytes4( { 0xFF, 0xFF, 0x80, 0x00 } ), bytes32( short_show.ball.deltay ) );

    TeamT team_l( "left", 0, 0, 0 );
    TeamT team_r( "right", 0, 0, 0 );
    showinfo_t2 show2;
    std::memset( &show2, 0, sizeof( show2 ) );
    convert( 'a', team_l, team_r, show, show2 );
    ASSERT_BYTES( Bytes4( { 0x00, 0x00, 0x40, 0x00 } ), bytes32( show2.ball.deltax ) );
    ASSERT_BYTES( Bytes4( { 0xFF, 0xFF, 0x80, 0x00 } ), bytes32( show2.ball.deltay ) );

    ShowInfoT back;
    convert( short_show, back );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.5, back.ball_.x_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 52.5, back.ball_.y_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.25, back.ball_.vx_, EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL( -0.5, back.ball_.vy_, EPS );
}

/*-------------------------------------------------------------------*/

#include <cppunit/BriefTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
#include <cppunit/extensions/TestFactoryRegistry.h>
#include <cppunit/TestResult.h>
#include <cppunit/TestResultCollector.h>
#include <cppunit/TestRunner.h>

int
main( int, char ** )
{
    // create the event manager and test controller
    CPPUNIT_NS::TestResult controller;

    // add a listner that collects test results
    CPPUNIT_NS::TestResultCollector result;
    controller.addListener( &result );

    // add a listener that prints dots as test run.
    CPPUNIT_NS::BriefTestProgressListener progress;
    controller.addListener( &progress );

    // add the top suite to the test runner.
    CPPUNIT_NS::TestRunner runner;
    runner.addTest( CPPUNIT_NS::TestFactoryRegistry::getRegistry().makeTest() );
    runner.run( controller );

    // output results in a compiler compatible format
    CPPUNIT_NS::CompilerOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    outputter.write();

    return result.wasSuccessful() ? 0 : 1;
}
