// -*-c++-*-

/*!
  \file heatmap.cpp
  \brief heatmap data class Source File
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "heatmap.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <system_error>
#include <utility>

#ifdef HAVE_LIBZ
#include <zlib.h>
#endif

// See docs/plan/2026-12-26-00_heatmap.md 4.1. F1-F10 are the details of the format,
// and S1-S17 are the decisions of the design.

namespace rcsc {

namespace {

//! the default number of the decimal places (S5)
const int DEFAULT_DIGITS = 3;

//! the largest number of the decimal places. A double has about 16 digits.
const int MAX_DIGITS = 9;

//! the powers of 10 for the decimal places. All of them are exact.
const double POWERS_OF_10[MAX_DIGITS + 1] = { 1.0, 1.0e1, 1.0e2, 1.0e3, 1.0e4, 1.0e5, 1.0e6, 1.0e7, 1.0e8, 1.0e9 };

//! the end of the name of the index numbers (F8)
constexpr std::string_view INDEX_SUFFIX = "#index";

//! the number of the items before the data, from the name to the encoding
constexpr int HEADER_ITEMS = 10;

constexpr double NO_VALUE = std::numeric_limits< double >::quiet_NaN();

/*!
  \brief the largest number of the steps that can be restored from the codes of 8 or 16 bits (S12).
  The codes for the values are 0 to top. The error is up to (width / top / 2), which must be
  smaller than half of the step.
*/
constexpr double
max_steps( const unsigned int top )
{
    return static_cast< double >( top - 1 );
}

constexpr unsigned int TOP_8 = 254; //!< the largest code for a value of 8 bits. 255 means no value.
constexpr unsigned int TOP_16 = 65534; //!< the largest code for a value of 16 bits. 65535 means no value.

/*!
  \brief set the reason of the failure
  \return always false
*/
bool
fail( std::string * error,
      const std::string & reason )
{
    if ( error )
    {
        *error = reason;
    }
    return false;
}

/*!
  \brief check if the value can be written with any encoding. A sentinel such as
  -std::numeric_limits< double >::max() cannot be a single precision number, and means no value (F10, S15).
*/
bool
is_legal_value( const double value )
{
    return std::fabs( value ) <= static_cast< double >( std::numeric_limits< float >::max() ); // false if NaN
}

/*!
  \brief check the characters of the name, which must be one item both in a line of the debug log
  and in a message of the debug client (F4)
*/
bool
is_legal_name( const std::string_view name )
{
    if ( name.empty()
         || static_cast< std::size_t >( Heatmap::MAX_NAME_LENGTH ) < name.length() )
    {
        return false;
    }

    for ( const char ch : name )
    {
        const unsigned char c = static_cast< unsigned char >( ch );
        if ( c <= 0x20
             || c == 0x7f
             || c == '"' || c == '\'' || c == '(' || c == ')' )
        {
            return false;
        }
    }
    return true;
}

/*!
  \brief round the value to the decimal places, to the same number as printf( "%.*f" ) prints
*/
double
round_to_digits( const double value,
                 const int digits )
{
    // The fast way is right unless the scaled value is near the middle of two integers,
    // where the error of the multiplication may change the result.
    const double scaled = value * POWERS_OF_10[digits];
    if ( std::fabs( scaled ) < 1.0e9 )
    {
        const double lower = std::floor( scaled );
        const double fraction = scaled - lower;
        if ( 1.0e-6 < std::fabs( fraction - 0.5 ) )
        {
            // 0.0 is added to change -0.0 to 0.0
            return ( fraction < 0.5 ? lower : lower + 1.0 ) / POWERS_OF_10[digits] + 0.0;
        }
    }

    char buf[64]; // up to 39 digits, because the value is legal
    const std::to_chars_result written
        = std::to_chars( buf, buf + sizeof( buf ), value, std::chars_format::fixed, digits );
    double result = value;
    if ( written.ec == std::errc() )
    {
        std::from_chars( buf, written.ptr, result );
    }
    return result + 0.0;
}

/*!
  \brief get the minimum and the maximum of the values other than NaN
*/
std::optional< Heatmap::Range >
get_range( const std::vector< double > & values )
{
    std::optional< Heatmap::Range > range;
    for ( const double v : values )
    {
        if ( std::isnan( v ) )
        {
            continue;
        }
        if ( ! range )
        {
            range = Heatmap::Range{ v, v };
        }
        else if ( v < range->min_ )
        {
            range->min_ = v;
        }
        else if ( range->max_ < v )
        {
            range->max_ = v;
        }
    }
    return range;
}

/*-------------------------------------------------------------------*/
// numbers in the text

/*!
  \brief add the shortest text from which the same number is read (S2). NO_VALUE is added as "nan".
*/
template< typename T >
void
append_number( std::string * to,
               const T value )
{
    char buf[32];
    const std::to_chars_result result = std::to_chars( buf, buf + sizeof( buf ), value );
    to->append( buf, result.ptr );
}

/*!
  \brief read a number, which must be the whole of the item
*/
template< typename T >
bool
parse_number( const std::string_view item,
              T * value )
{
    const char * const end = item.data() + item.size();
    const std::from_chars_result result = std::from_chars( item.data(), end, *value );
    return result.ec == std::errc()
        && result.ptr == end;
}

bool
is_space( const char c )
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/*!
  \brief take the first item separated by spaces
  \param rest the text. The item is removed from it.
  \return the item. empty if there is no more item.
*/
std::string_view
next_item( std::string_view * rest )
{
    std::size_t begin = 0;
    while ( begin < rest->size() && is_space( ( *rest )[begin] ) )
    {
        ++begin;
    }
    std::size_t end = begin;
    while ( end < rest->size() && ! is_space( ( *rest )[end] ) )
    {
        ++end;
    }

    const std::string_view item = rest->substr( begin, end - begin );
    rest->remove_prefix( end );
    return item;
}

/*-------------------------------------------------------------------*/
// base64 (RFC 4648, with the padding and without newlines)

constexpr std::string_view BASE64_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string
encode_base64( const std::string & data )
{
    const std::size_t size = data.size();
    std::string text;
    text.reserve( ( size + 2 ) / 3 * 4 );

    for ( std::size_t i = 0; i < size; i += 3 )
    {
        std::uint32_t bits = static_cast< std::uint32_t >( static_cast< unsigned char >( data[i] ) ) << 16;
        if ( i + 1 < size ) bits |= static_cast< std::uint32_t >( static_cast< unsigned char >( data[i + 1] ) ) << 8;
        if ( i + 2 < size ) bits |= static_cast< std::uint32_t >( static_cast< unsigned char >( data[i + 2] ) );

        text.push_back( BASE64_CHARS[( bits >> 18 ) & 0x3f] );
        text.push_back( BASE64_CHARS[( bits >> 12 ) & 0x3f] );
        text.push_back( i + 1 < size ? BASE64_CHARS[( bits >> 6 ) & 0x3f] : '=' );
        text.push_back( i + 2 < size ? BASE64_CHARS[bits & 0x3f] : '=' );
    }
    return text;
}

/*!
  \brief get the number of 6 bits of the character
  \return -1 if the character is illegal
*/
int
base64_number( const char c )
{
    if ( 'A' <= c && c <= 'Z' ) return c - 'A';
    if ( 'a' <= c && c <= 'z' ) return c - 'a' + 26;
    if ( '0' <= c && c <= '9' ) return c - '0' + 52;
    if ( c == '+' ) return 62;
    if ( c == '/' ) return 63;
    return -1;
}

/*!
  \brief get the data from the text
  \return std::nullopt if the text is broken
*/
std::optional< std::string >
decode_base64( const std::string_view text )
{
    if ( text.empty()
         || text.size() % 4 != 0 )
    {
        return std::nullopt;
    }

    std::size_t length = text.size();
    while ( text.size() - length < 2
            && text[length - 1] == '=' )
    {
        --length;
    }

    std::string data;
    data.reserve( text.size() / 4 * 3 );

    std::uint32_t bits = 0;
    int n_bits = 0;
    for ( std::size_t i = 0; i < length; ++i )
    {
        const int number = base64_number( text[i] );
        if ( number < 0 )
        {
            return std::nullopt;
        }

        bits = ( bits << 6 ) | static_cast< std::uint32_t >( number );
        n_bits += 6;
        if ( 8 <= n_bits )
        {
            n_bits -= 8;
            data.push_back( static_cast< char >( ( bits >> n_bits ) & 0xff ) );
        }
    }
    return data;
}

/*-------------------------------------------------------------------*/
// zlib. rcsc::GZCompressor is not used, because its output is not a complete zlib stream (S2 of soccerwindow2).

/*!
  \brief compress the data
  \return the zlib stream. std::nullopt if librcsc is built without zlib.
*/
std::optional< std::string >
compress_data( const std::string & data )
{
#ifdef HAVE_LIBZ
    uLongf size = compressBound( static_cast< uLong >( data.size() ) );
    std::string compressed( size, '\0' );
    if ( compress2( reinterpret_cast< Bytef * >( compressed.data() ), &size,
                    reinterpret_cast< const Bytef * >( data.data() ), static_cast< uLong >( data.size() ),
                    Z_DEFAULT_COMPRESSION ) != Z_OK )
    {
        return std::nullopt;
    }
    compressed.resize( size );
    return compressed;
#else
    static_cast< void >( data );
    return std::nullopt;
#endif
}

/*!
  \brief decompress the data, whose size is known from the grid (S7)
  \param compressed the zlib stream
  \param size the size of the decompressed data
  \param error the reason of the failure
  \return the decompressed data. std::nullopt if it failed.
*/
std::optional< std::string >
decompress_data( const std::string & compressed,
                 const std::size_t size,
                 std::string * error )
{
#ifdef HAVE_LIBZ
    std::string data( size, '\0' );
    uLongf written = static_cast< uLongf >( size );
    if ( uncompress( reinterpret_cast< Bytef * >( data.data() ), &written,
                     reinterpret_cast< const Bytef * >( compressed.data() ),
                     static_cast< uLong >( compressed.size() ) ) != Z_OK
         || written != size )
    {
        fail( error, "the compressed data are broken, or do not match the number of the cells" );
        return std::nullopt;
    }
    return data;
#else
    static_cast< void >( compressed );
    static_cast< void >( size );
    fail( error, "the data are compressed, but librcsc is built without zlib" );
    return std::nullopt;
#endif
}

/*-------------------------------------------------------------------*/
// the values and the codes

/*!
  \brief add the unsigned integer in little endian
*/
void
append_bytes( std::string * to,
              const std::uint32_t code,
              const int bits )
{
    for ( int shift = 0; shift < bits; shift += 8 )
    {
        to->push_back( static_cast< char >( ( code >> shift ) & 0xff ) );
    }
}

/*!
  \brief make the bytes of the values
  \param values the values. NaN means no value.
  \param min_value the minimum of the values
  \param max_value the maximum of the values
  \param bits the number of the bits of each value
*/
std::string
make_codes( const std::vector< double > & values,
            const double min_value,
            const double max_value,
            const int bits )
{
    std::string data;
    data.reserve( values.size() * ( bits / 8 ) );

    if ( bits == 32 )
    {
        for ( const double v : values )
        {
            const float f = ( std::isnan( v )
                              ? std::numeric_limits< float >::quiet_NaN()
                              : static_cast< float >( v ) );
            append_bytes( &data, std::bit_cast< std::uint32_t >( f ), bits );
        }
        return data;
    }

    const unsigned int top = ( bits == 8 ? TOP_8 : TOP_16 );
    const double width = max_value - min_value;
    for ( const double v : values )
    {
        unsigned int code = top + 1;
        if ( ! std::isnan( v ) )
        {
            code = ( width <= 0.0
                     ? 0
                     : std::min( top, static_cast< unsigned int >( std::lround( ( v - min_value ) / width * top ) ) ) );
        }
        append_bytes( &data, code, bits );
    }
    return data;
}

/*!
  \brief get the values from the bytes
  \param data the bytes, whose size matches the number of the values
  \param min_value the minimum of the values
  \param max_value the maximum of the values
  \param bits the number of the bits of each value
  \param values the destination, which has the elements for all cells
  \return false if a value is illegal
*/
bool
read_codes( const std::string & data,
            const double min_value,
            const double max_value,
            const int bits,
            std::vector< double > * values )
{
    const unsigned int top = ( bits == 8 ? TOP_8 : TOP_16 );
    const double width = max_value - min_value;

    std::size_t pos = 0;
    for ( double & v : *values )
    {
        std::uint32_t code = 0;
        for ( int shift = 0; shift < bits; shift += 8 )
        {
            code |= static_cast< std::uint32_t >( static_cast< unsigned char >( data[pos] ) ) << shift;
            ++pos;
        }

        if ( bits == 32 )
        {
            v = std::bit_cast< float >( code );
            if ( std::isnan( v ) )
            {
                continue;
            }
        }
        else if ( code == top + 1 )
        {
            v = NO_VALUE;
            continue;
        }
        else
        {
            // the maximum is restored exactly
            v = ( code == top
                  ? max_value
                  : min_value + width * code / top );
        }

        // also false if the range is "nan", which means that no cell has a value (F1)
        if ( std::isnan( min_value )
             || ! is_legal_value( v ) )
        {
            return false;
        }
    }
    return true;
}

/*!
  \brief read the numbers separated by spaces
  \return false if the number of them is not that of the cells, or if a value is illegal
*/
bool
read_numbers( std::string_view text,
              std::vector< double > * values )
{
    for ( double & v : *values )
    {
        if ( ! parse_number( next_item( &text ), &v ) )
        {
            return false;
        }
        if ( std::isnan( v ) )
        {
            v = NO_VALUE;
        }
        else if ( ! is_legal_value( v ) )
        {
            return false;
        }
    }
    return next_item( &text ).empty();
}

/*!
  \brief get the number of the bits of the encoding
  \return 0 for the text of numbers. -1 if the encoding is unknown.
*/
int
encoding_bits( const std::string_view encoding )
{
    if ( encoding == "z8" || encoding == "b8" ) return 8;
    if ( encoding == "z16" || encoding == "b16" ) return 16;
    if ( encoding == "z32" || encoding == "b32" ) return 32;
    if ( encoding == "v" ) return 0;
    return -1;
}

/*!
  \brief make the text of the values on the grid
  \param name the name, which can be different from that of the heatmap
  \param grid the heatmap that has the grid
  \param values the values to be written. They are rounded if the number of the decimal places is specified.
  \param header_range the range to be written in the header. It is widened to contain all values (S18).
  \param precision how finely the values are written
*/
std::string
make_text( const std::string & name,
           const Heatmap & grid,
           std::vector< double > values,
           const std::optional< Heatmap::Range > & header_range,
           const Heatmap::Precision & precision )
{
    if ( 0 <= precision.digits() )
    {
        for ( double & v : values )
        {
            if ( ! std::isnan( v ) )
            {
                v = round_to_digits( v, precision.digits() );
            }
        }
    }

    // NaN if no cell has a value (F1), even if the range is specified (S20)
    Heatmap::Range range = get_range( values ).value_or( Heatmap::Range{ NO_VALUE, NO_VALUE } );
    if ( header_range
         && ! std::isnan( range.min_ ) )
    {
        range.min_ = std::min( range.min_, header_range->min_ );
        range.max_ = std::max( range.max_, header_range->max_ );
    }

    int bits = precision.bits();
    if ( 0 <= precision.digits() )
    {
        // The difference is near an integer, because the values are rounded. The specified range is not
        // rounded, but the error is still smaller than half of the step: (max_steps + 0.5) / top / 2 < 0.5
        const double steps = ( std::isnan( range.min_ )
                               ? 0.0
                               : std::round( ( range.max_ - range.min_ ) * POWERS_OF_10[precision.digits()] ) );
        bits = ( steps <= max_steps( TOP_8 ) ? 8
                 : steps <= max_steps( TOP_16 ) ? 16
                 : 32 );
    }

    std::string text = name;
    text += ' ';
    append_number( &text, grid.cols() );
    text += ' ';
    append_number( &text, grid.rows() );
    for ( const double v : { grid.left(), grid.top(), grid.cellWidth(), grid.cellHeight(), range.min_, range.max_ } )
    {
        text += ' ';
        append_number( &text, v );
    }

    const std::string data = make_codes( values, range.min_, range.max_, bits );
    const std::optional< std::string > compressed = compress_data( data );

    text += ( compressed ? " z" : " b" );
    append_number( &text, bits );
    text += ' ';
    text += encode_base64( compressed ? *compressed : data );
    return text;
}

/*!
  \brief check the name and the grid, before the memory for the cells is allocated (S7)
*/
bool
check_grid( const Heatmap::Header & header,
            std::string * error )
{
    if ( ! is_legal_name( header.name_ ) )
    {
        return fail( error, "illegal name" );
    }

    if ( header.cols_ <= 0
         || header.rows_ <= 0 )
    {
        return fail( error, "the number of the columns or the rows is not positive" );
    }

    if ( Heatmap::MAX_CELLS / header.cols_ < header.rows_ )
    {
        return fail( error, "too many cells" );
    }

    if ( ! ( 0.0 < header.cell_width_ )
         || ! ( 0.0 < header.cell_height_ )
         || ! is_legal_value( header.cell_width_ )
         || ! is_legal_value( header.cell_height_ )
         || ! is_legal_value( header.left_ )
         || ! is_legal_value( header.top_ ) )
    {
        return fail( error, "illegal position or size of the cells" );
    }

    return true;
}

/*!
  \brief get the number of the cells that cover the length (S14)
  \return 0 if the length or the size of the cell is not positive, or if there are too many cells
*/
int
count_cells( const double length,
             const double cell_size )
{
    const double ratio = length / cell_size;
    if ( ! ( 0.0 < length )
         || ! ( 0.0 < cell_size )
         || ! ( ratio <= Heatmap::MAX_CELLS ) )
    {
        return 0;
    }

    // ignore the rounding error, e.g. 0.3 / 0.1 is not 3
    const double nearest = std::round( ratio );
    if ( 0.0 < nearest
         && std::fabs( ratio - nearest ) < 1.0e-6 )
    {
        return static_cast< int >( nearest );
    }
    return static_cast< int >( std::ceil( ratio ) );
}

}

/*-------------------------------------------------------------------*/
/*!

*/
Heatmap::Precision::Precision()
    : M_digits( DEFAULT_DIGITS ),
      M_bits( 0 )
{

}

/*-------------------------------------------------------------------*/
/*!

*/
Heatmap::Precision::Precision( const int digits )
    : M_digits( std::clamp( digits, 0, MAX_DIGITS ) ),
      M_bits( 0 )
{

}

/*-------------------------------------------------------------------*/
/*!

*/
Heatmap::Heatmap()
    : M_cols( 0 ),
      M_rows( 0 ),
      M_left( 0.0 ),
      M_top( 0.0 ),
      M_cell_width( 0.0 ),
      M_cell_height( 0.0 )
{

}

/*-------------------------------------------------------------------*/
/*!

*/
Heatmap::Heatmap( const std::string & name,
                  const Rect2D & rect,
                  const double cell_width,
                  const double cell_height )
    : Heatmap()
{
    if ( is_index_name( name ) )
    {
        return;
    }

    Header header;
    header.name_ = name;
    header.cols_ = count_cells( rect.size().length(), cell_width );
    header.rows_ = count_cells( rect.size().width(), cell_height );
    header.left_ = rect.left();
    header.top_ = rect.top();
    header.cell_width_ = cell_width;
    header.cell_height_ = cell_height;
    init( header );
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::init( const Header & header )
{
    if ( ! check_grid( header, nullptr ) )
    {
        return false;
    }

    M_name = header.name_;
    M_cols = header.cols_;
    M_rows = header.rows_;
    M_left = header.left_;
    M_top = header.top_;
    M_cell_width = header.cell_width_;
    M_cell_height = header.cell_height_;
    M_values.assign( static_cast< std::size_t >( M_cols ) * M_rows, NO_VALUE );
    M_indexes.clear();
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
Heatmap
Heatmap::from_first_cell( const std::string & name,
                          const Vector2D & center,
                          const double cell_width,
                          const double cell_height,
                          const int cols,
                          const int rows )
{
    Heatmap heatmap;
    if ( is_index_name( name ) )
    {
        return heatmap;
    }

    Header header;
    header.name_ = name;
    header.cols_ = cols;
    header.rows_ = rows;
    header.left_ = center.x - cell_width * 0.5;
    header.top_ = center.y - cell_height * 0.5;
    header.cell_width_ = cell_width;
    header.cell_height_ = cell_height;
    heatmap.init( header );
    return heatmap;
}

/*-------------------------------------------------------------------*/
/*!

*/
Rect2D
Heatmap::rect() const
{
    return Rect2D( Vector2D( M_left, M_top ),
                   Size2D( M_cols * M_cell_width, M_rows * M_cell_height ) );
}

/*-------------------------------------------------------------------*/
/*!

*/
std::optional< Heatmap::Cell >
Heatmap::cellAt( const Vector2D & pos ) const
{
    if ( ! isValid() )
    {
        return std::nullopt;
    }

    const double col = std::floor( ( pos.x - M_left ) / M_cell_width );
    const double row = std::floor( ( pos.y - M_top ) / M_cell_height );
    if ( 0.0 <= col && col < M_cols
         && 0.0 <= row && row < M_rows )
    {
        return Cell{ static_cast< int >( col ), static_cast< int >( row ) };
    }
    return std::nullopt;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::setValue( const int col,
                   const int row,
                   const double value )
{
    if ( ! contains( col, row ) )
    {
        return false;
    }

    M_values[ static_cast< std::size_t >( row ) * M_cols + col ] = ( is_legal_value( value )
                                                                      ? value
                                                                      : NO_VALUE );
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::setValue( const Vector2D & pos,
                   const double value )
{
    const std::optional< Cell > cell = cellAt( pos );
    return cell
        && setValue( cell->col_, cell->row_, value );
}

/*-------------------------------------------------------------------*/
/*!

*/
double
Heatmap::value( const Vector2D & pos ) const
{
    const std::optional< Cell > cell = cellAt( pos );
    return ( cell
             ? value( cell->col_, cell->row_ )
             : NO_VALUE );
}

/*-------------------------------------------------------------------*/
/*!

*/
std::optional< Heatmap::Range >
Heatmap::valueRange() const
{
    return get_range( M_values );
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::setHeaderRange( const double min_value,
                         const double max_value )
{
    if ( ! is_legal_value( min_value )
         || ! is_legal_value( max_value )
         || max_value < min_value )
    {
        return false;
    }

    M_header_range = Range{ min_value + 0.0, max_value + 0.0 }; // -0.0 is written as "0"
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::setIndex( const int col,
                   const int row,
                   const int index )
{
    if ( ! contains( col, row )
         || static_cast< std::size_t >( MAX_NAME_LENGTH ) < M_name.length() + INDEX_SUFFIX.length() )
    {
        return false;
    }

    if ( index != NO_INDEX
         && ( index < -MAX_INDEX || MAX_INDEX < index ) )
    {
        return false;
    }

    if ( M_indexes.empty() )
    {
        M_indexes.assign( M_values.size(), NO_INDEX );
    }
    M_indexes[ static_cast< std::size_t >( row ) * M_cols + col ] = index;
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::setIndex( const Vector2D & pos,
                   const int index )
{
    const std::optional< Cell > cell = cellAt( pos );
    return cell
        && setIndex( cell->col_, cell->row_, index );
}

/*-------------------------------------------------------------------*/
/*!

*/
int
Heatmap::index( const Vector2D & pos ) const
{
    const std::optional< Cell > cell = cellAt( pos );
    return ( cell
             ? index( cell->col_, cell->row_ )
             : NO_INDEX );
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::hasIndex() const
{
    return std::any_of( M_indexes.begin(), M_indexes.end(),
                        []( const int i ) { return i != NO_INDEX; } );
}

/*-------------------------------------------------------------------*/
/*!

*/
std::string
Heatmap::encode( const Precision & precision ) const
{
    if ( ! isValid() )
    {
        return std::string();
    }

    return make_text( M_name, *this, M_values, M_header_range, precision );
}

/*-------------------------------------------------------------------*/
/*!

*/
std::string
Heatmap::encodeIndex() const
{
    if ( ! hasIndex() )
    {
        return std::string();
    }

    std::vector< double > values( M_indexes.size(), NO_VALUE );
    for ( std::size_t i = 0; i < M_indexes.size(); ++i )
    {
        if ( M_indexes[i] != NO_INDEX )
        {
            values[i] = M_indexes[i];
        }
    }

    // integers. The range given by setHeaderRange() is that of the values.
    return make_text( M_name + std::string( INDEX_SUFFIX ), *this, std::move( values ), std::nullopt, Precision( 0 ) );
}

/*-------------------------------------------------------------------*/
/*!

*/
std::optional< Heatmap >
Heatmap::parse( const std::string_view text,
                std::string * error )
{
    const std::optional< Header > header = parse_header( text, error );
    if ( ! header )
    {
        return std::nullopt;
    }

    // the data follow the items of the header
    std::string_view rest = text;
    for ( int i = 0; i < HEADER_ITEMS; ++i )
    {
        next_item( &rest );
    }

    const int bits = encoding_bits( header->encoding_ );
    const std::size_t n_cells = static_cast< std::size_t >( header->cols_ ) * header->rows_;

    std::optional< std::string > data;
    if ( bits != 0 )
    {
        const std::size_t size = n_cells * ( bits / 8 );
        const std::string_view base64 = next_item( &rest );
        const bool is_compressed = ( header->encoding_[0] == 'z' );

        // the length of the data without the compression is known, so it is checked before decoding
        if ( next_item( &rest ).empty()
             && ( is_compressed || base64.size() == ( size + 2 ) / 3 * 4 ) )
        {
            data = decode_base64( base64 );
        }

        if ( ! data
             || ( ! is_compressed && data->size() != size ) )
        {
            fail( error, "the data are not base64, or do not match the number of the cells" );
            return std::nullopt;
        }

        if ( is_compressed )
        {
            data = decompress_data( *data, size, error );
            if ( ! data )
            {
                return std::nullopt;
            }
        }
    }

    Heatmap heatmap;
    heatmap.init( *header );
    if ( ! ( bits == 0
             ? read_numbers( rest, &heatmap.M_values )
             : read_codes( *data, header->min_value_, header->max_value_, bits, &heatmap.M_values ) ) )
    {
        fail( error, "illegal value, or the number of the values does not match that of the cells" );
        return std::nullopt;
    }

    return heatmap;
}

/*-------------------------------------------------------------------*/
/*!

*/
std::optional< Heatmap::Header >
Heatmap::parse_header( const std::string_view text,
                       std::string * error )
{
    std::string_view rest = text;

    // HEADER_ITEMS items are read here
    Header header;
    header.name_ = next_item( &rest );
    if ( ! parse_number( next_item( &rest ), &header.cols_ )
         || ! parse_number( next_item( &rest ), &header.rows_ )
         || ! parse_number( next_item( &rest ), &header.left_ )
         || ! parse_number( next_item( &rest ), &header.top_ )
         || ! parse_number( next_item( &rest ), &header.cell_width_ )
         || ! parse_number( next_item( &rest ), &header.cell_height_ )
         || ! parse_number( next_item( &rest ), &header.min_value_ )
         || ! parse_number( next_item( &rest ), &header.max_value_ ) )
    {
        fail( error, "illegal number in the header" );
        return std::nullopt;
    }
    header.encoding_ = next_item( &rest );

    if ( ! check_grid( header, error ) )
    {
        return std::nullopt;
    }

    if ( std::isnan( header.min_value_ ) && std::isnan( header.max_value_ ) )
    {
        header.min_value_ = header.max_value_ = NO_VALUE;
    }
    else if ( ! is_legal_value( header.min_value_ )
              || ! is_legal_value( header.max_value_ )
              || header.max_value_ < header.min_value_ )
    {
        fail( error, "illegal range of the values" );
        return std::nullopt;
    }

    if ( encoding_bits( header.encoding_ ) < 0 )
    {
        fail( error, "unknown encoding" );
        return std::nullopt;
    }

    return header;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::is_index_name( const std::string_view name )
{
    return name.ends_with( INDEX_SUFFIX );
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
Heatmap::takeIndex( const Heatmap & index_map )
{
    if ( ! isValid()
         || index_map.M_name != M_name + std::string( INDEX_SUFFIX )
         || index_map.M_cols != M_cols
         || index_map.M_rows != M_rows
         || index_map.M_left != M_left
         || index_map.M_top != M_top
         || index_map.M_cell_width != M_cell_width
         || index_map.M_cell_height != M_cell_height )
    {
        return false;
    }

    M_indexes.assign( M_values.size(), NO_INDEX );
    for ( std::size_t i = 0; i < M_indexes.size(); ++i )
    {
        const double v = index_map.M_values[i];
        if ( std::fabs( v ) <= MAX_INDEX ) // false if NaN
        {
            M_indexes[i] = static_cast< int >( std::lround( v ) );
        }
    }
    return true;
}

}
