// -*-c++-*-

/*!
  \file heatmap.h
  \brief heatmap data class Header File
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

#ifndef RCSC_COMMON_HEATMAP_H
#define RCSC_COMMON_HEATMAP_H

#include <rcsc/geom/rect_2d.h>
#include <rcsc/geom/vector_2d.h>

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rcsc {

/*!
  \class Heatmap
  \brief values on the cells of a grid, which soccerwindow2 paints on the field

  The grid covers any rectangle: the whole field, or only the area around a player.
  Each cell has a value, or no value. Each cell can also have an index number, e.g. the number
  that the agent prints to the debug log when it evaluates the cell.

  This class writes and reads the text of one line, which is common to the debug log, the messages
  of the debug client, and the files made by the other tools:

  \verbatim
  <name> <cols> <rows> <left> <top> <cell_width> <cell_height> <min> <max> <encoding> <data>
  \endverbatim

  - name: 1 to 64 bytes without spaces, control characters, quotation marks and parentheses.
    A name that ends with "#index" is that of the index numbers of the cells.
  - cols, rows: the number of the columns and the rows. The number of the cells is up to 1000000.
  - left, top: the outer corner of the first cell (not its center).
    The values are written row by row from there (the y value increases downward).
  - min, max: the range that contains all values. This is their minimum and maximum, or a wider range
    given by setHeaderRange(). Both are "nan" if no cell has a value.
  - encoding, data:
    - z8, z16: unsigned integers of 8 or 16 bits (little endian), compressed by zlib, in base64.
      The largest number (255 or 65535) means no value. The others divide the range from min to max equally.
    - z32: single precision floating point numbers (little endian), compressed by zlib, in base64.
      NaN means no value.
    - b8, b16, b32: the same data without the compression, written by librcsc built without zlib.
    - v: numbers separated by spaces. "nan" means no value. This is only read.

  The design is written in docs/plan/2026-12-26-00_heatmap.md.

  \code
  // the area of 20 m x 20 m around the player, with the cells of 0.5 m
  Heatmap heatmap( "evaluation", Rect2D::from_center( pos, 20.0, 20.0 ), 0.5, 0.5 );
  int count = 0;
  for ( int col = 0; col < heatmap.cols(); ++col )
  {
      for ( int row = 0; row < heatmap.rows(); ++row )
      {
          const Vector2D point = heatmap.cellCenter( col, row );
          ++count;
          heatmap.setIndex( col, row, count );
          if ( isSuitable( point ) )
          {
              heatmap.setValue( col, row, evaluate( point ) );
          }
      }
  }
  \endcode
 */
class Heatmap {
public:

    static constexpr int MAX_CELLS = 1000000; //!< the largest number of the cells
    static constexpr int MAX_NAME_LENGTH = 64; //!< the largest length of the name in bytes
    static constexpr int MAX_INDEX = 16777216; //!< the largest absolute value of the index numbers
    static constexpr int NO_INDEX = std::numeric_limits< int >::min(); //!< the index number of a cell that has none

    /*!
      \class Precision
      \brief how finely the values of a heatmap are written

      By default, the values are rounded to 3 decimal places, and written with the fewest bits
      that can hold all of them. If a reader prints the values with the same number of the decimal
      places, it gets the same numbers as the writer printing the original values (e.g. by "%.3f").

      An integer is converted to the number of the decimal places (not to the number of the bits).
      \code
      heatmap.encode();                              // 3 decimal places
      heatmap.encode( 1 );                           // 1 decimal place
      heatmap.encode( Heatmap::Precision::bits8() ); // 255 levels, enough to paint the cells
      \endcode
     */
    class Precision {
    private:

        int M_digits; //!< the number of the decimal places. -1 if the number of the bits is specified.
        int M_bits; //!< the number of the bits of each value. 0 if it is chosen from the values.

        /*!
          \brief construct with all variables
          \param digits the number of the decimal places
          \param bits the number of the bits
         */
        Precision( const int digits,
                   const int bits )
            : M_digits( digits ),
              M_bits( bits )
          { }

    public:

        /*!
          \brief the default precision (3 decimal places)
         */
        Precision();

        /*!
          \brief specify the number of the decimal places. This is not explicit, so that an integer can be given.
          \param digits the number of the decimal places. It is limited to the range from 0 to 9.

          8 bits are used if the width of the range in the header is up to 253 steps (e.g. 0.253 for 3 decimal places),
          and 16 bits up to 65533 steps (e.g. 65.533).
          Otherwise the values are written as single precision floating point numbers, which have about 7 digits.
          The range in the header is that of the values, or a wider one given by setHeaderRange().
         */
        Precision( const int digits );

        /*!
          \brief 8 bits for each value. The values are not rounded to decimal places.
          The error is up to 1/508 of the width of the range in the header.
          \return new object
         */
        static
        Precision bits8()
          {
              return Precision( -1, 8 );
          }

        /*!
          \brief 16 bits for each value. The values are not rounded to decimal places.
          The error is up to 1/131068 of the width of the range in the header.
          \return new object
         */
        static
        Precision bits16()
          {
              return Precision( -1, 16 );
          }

        /*!
          \brief a single precision floating point number for each value
          \return new object
         */
        static
        Precision bits32()
          {
              return Precision( -1, 32 );
          }

        /*!
          \brief get the number of the decimal places
          \return the number of the decimal places. -1 if the number of the bits is specified.
         */
        int digits() const
          {
              return M_digits;
          }

        /*!
          \brief get the number of the bits of each value
          \return 8, 16 or 32. 0 if the number of the decimal places is specified.
         */
        int bits() const
          {
              return M_bits;
          }
    };

    /*!
      \struct Cell
      \brief the position of a cell in the grid
     */
    struct Cell {
        int col_; //!< the column number from 0
        int row_; //!< the row number from 0
    };

    /*!
      \struct Range
      \brief the range of the values
     */
    struct Range {
        double min_; //!< the minimum of the values
        double max_; //!< the maximum of the values
    };

    /*!
      \struct Header
      \brief the items of the text other than the data
     */
    struct Header {
        std::string name_; //!< the name of the heatmap
        int cols_ = 0; //!< the number of the columns
        int rows_ = 0; //!< the number of the rows
        double left_ = 0.0; //!< the left x of the grid
        double top_ = 0.0; //!< the top y of the grid
        double cell_width_ = 0.0; //!< the length of a cell in the x direction
        double cell_height_ = 0.0; //!< the length of a cell in the y direction
        double min_value_ = std::numeric_limits< double >::quiet_NaN(); //!< the lower end of the range. NaN if there is no value.
        double max_value_ = std::numeric_limits< double >::quiet_NaN(); //!< the upper end of the range. NaN if there is no value.
        std::string encoding_; //!< the name of the encoding (e.g. "z8")
    };

private:

    std::string M_name; //!< the name of the heatmap
    int M_cols; //!< the number of the columns. 0 if the heatmap is invalid.
    int M_rows; //!< the number of the rows. 0 if the heatmap is invalid.
    double M_left; //!< the left x of the grid
    double M_top; //!< the top y of the grid
    double M_cell_width; //!< the length of a cell in the x direction
    double M_cell_height; //!< the length of a cell in the y direction

    std::vector< double > M_values; //!< the values of the cells, row by row. NaN means no value.
    std::vector< int > M_indexes; //!< the index numbers of the cells, row by row. empty if no cell has it.

    std::optional< Range > M_header_range; //!< the range given by setHeaderRange()

public:

    /*!
      \brief create an invalid heatmap, which has no cell
     */
    Heatmap();

    /*!
      \brief create a heatmap that covers the rectangle. No cell has a value.
      \param name the name of the heatmap. soccerwindow2 shows the heatmap chosen by the name.
      \param rect the rectangle on the field. It can be outside of the pitch.
      \param cell_width the length of a cell in the x direction
      \param cell_height the length of a cell in the y direction

      The left top corner of the first cell is that of the rectangle.
      If the rectangle is not divisible by the size of the cell, the grid is extended to the right and the bottom.

      If the points to be evaluated are already decided, use from_first_cell(), so that they are
      not on the borders of the cells. A point on a border may be in the next cell because of
      the rounding error.

      The heatmap is invalid if the name or the grid is illegal. See isValid().
     */
    Heatmap( const std::string & name,
             const Rect2D & rect,
             const double cell_width,
             const double cell_height );

private:

    /*!
      \brief set the name and the grid, and make the cells without values. This is not changed if they are illegal.
      \param header the items other than the data
      \return false if they are illegal
     */
    bool init( const Header & header );

public:

    /*!
      \brief create a heatmap whose cells have the points to be evaluated at their centers. No cell has a value.
      \param name the name of the heatmap
      \param center the center of the first cell (the left top one)
      \param cell_width the length of a cell in the x direction (the interval of the points)
      \param cell_height the length of a cell in the y direction (the interval of the points)
      \param cols the number of the columns
      \param rows the number of the rows
      \return new heatmap. It is invalid if the name or the grid is illegal. See isValid().
     */
    static
    Heatmap from_first_cell( const std::string & name,
                             const Vector2D & center,
                             const double cell_width,
                             const double cell_height,
                             const int cols,
                             const int rows );

    /*!
      \brief check if the heatmap has cells. An invalid heatmap accepts no value, and is not written.
      \return true if the name and the grid are legal
     */
    bool isValid() const
      {
          return 0 < M_cols;
      }

    /*!
      \brief get the name
      \return const reference to the name
     */
    const std::string & name() const
      {
          return M_name;
      }

    /*!
      \brief get the number of the columns
      \return the number of the columns
     */
    int cols() const
      {
          return M_cols;
      }

    /*!
      \brief get the number of the rows
      \return the number of the rows
     */
    int rows() const
      {
          return M_rows;
      }

    /*!
      \brief get the left x of the grid
      \return the x coordinate of the left side of the first column
     */
    double left() const
      {
          return M_left;
      }

    /*!
      \brief get the top y of the grid
      \return the y coordinate of the top side of the first row
     */
    double top() const
      {
          return M_top;
      }

    /*!
      \brief get the length of a cell in the x direction
      \return the length of a cell
     */
    double cellWidth() const
      {
          return M_cell_width;
      }

    /*!
      \brief get the length of a cell in the y direction
      \return the length of a cell
     */
    double cellHeight() const
      {
          return M_cell_height;
      }

    /*!
      \brief get the rectangle covered by the cells
      \return the rectangle on the field
     */
    Rect2D rect() const;

    /*!
      \brief get the center of the cell
      \param col the column number from 0
      \param row the row number from 0
      \return the point on the field. The numbers out of the grid are not checked.
     */
    Vector2D cellCenter( const int col,
                         const int row ) const
      {
          return Vector2D( M_left + ( col + 0.5 ) * M_cell_width,
                           M_top + ( row + 0.5 ) * M_cell_height );
      }

    /*!
      \brief get the cell that contains the point. A cell has its left and top sides, but not its right and bottom sides.
      \param pos the point on the field
      \return the position of the cell. std::nullopt if the point is out of the grid.
     */
    std::optional< Cell > cellAt( const Vector2D & pos ) const;

    /*!
      \brief get the number of the cell counted row by row from 0 at the left top.
      soccerwindow2 can show the same number without any additional data.
      \param col the column number from 0
      \param row the row number from 0
      \return the number of the cell. -1 if it is out of the grid.
     */
    int cellNumber( const int col,
                    const int row ) const
      {
          return ( contains( col, row )
                   ? row * M_cols + col
                   : -1 );
      }

    /*!
      \brief set the value of the cell
      \param col the column number from 0
      \param row the row number from 0
      \param value the new value. If it is NaN or infinity, or if its absolute value is larger than the maximum
      of the single precision floating point number (e.g. -std::numeric_limits< double >::max()),
      the cell has no value.
      \return false if the cell is out of the grid. Nothing is changed.
     */
    bool setValue( const int col,
                   const int row,
                   const double value );

    /*!
      \brief set the value of the cell that contains the point
      \param pos the point on the field
      \param value the new value. See the other setValue().
      \return false if the point is out of the grid. Nothing is changed.
     */
    bool setValue( const Vector2D & pos,
                   const double value );

    /*!
      \brief get the value of the cell
      \param col the column number from 0
      \param row the row number from 0
      \return the value. NaN if the cell has no value or is out of the grid.
     */
    double value( const int col,
                  const int row ) const
      {
          return ( contains( col, row )
                   ? M_values[ static_cast< std::size_t >( row ) * M_cols + col ]
                   : std::numeric_limits< double >::quiet_NaN() );
      }

    /*!
      \brief get the value of the cell that contains the point
      \param pos the point on the field
      \return the value. NaN if the cell has no value or the point is out of the grid.
     */
    double value( const Vector2D & pos ) const;

    /*!
      \brief get the minimum and the maximum of the values, by checking all cells
      \return the range of the values, not that given by setHeaderRange(). std::nullopt if no cell has a value.
     */
    std::optional< Range > valueRange() const;

    /*!
      \brief set the range written in the header of the text, instead of the minimum and the maximum of the values.
      \param min_value the lower end of the range
      \param max_value the upper end of the range. It can be the same as the lower end.
      \return false if min_value is larger than max_value, or if either of them is NaN, infinity, or larger than
      the maximum of the single precision floating point number in the absolute value. Nothing is changed.

      soccerwindow2 decides the colors by the range in the header. If the same range (e.g. the theoretical one)
      is written in every cycle, the same color always means the same value.
      \code
      heatmap.setHeaderRange( 0.0, 1.0 ); // the evaluated values are always from 0 to 1
      \endcode

      If some values are out of the range, it is widened to contain them when the text is made.
      Do not set a value such as -1000 to the cells to be excluded. Leave them without a value.
      If no cell has a value, "nan" is written instead of the range.

      A wider range may need more bits for the same number of the decimal places (see Precision),
      and makes the error larger if 8 or 16 bits are specified.

      The heatmap made by parse() does not have this range. Use parse_header() to get it.
     */
    bool setHeaderRange( const double min_value,
                         const double max_value );

    /*!
      \brief set the index number of the cell. A cell without a value can have it.
      \param col the column number from 0
      \param row the row number from 0
      \param index the index number, or NO_INDEX to remove it
      \return false if the cell is out of the grid, if the absolute value of the number is larger than MAX_INDEX,
      or if the name of the heatmap is longer than 58 bytes ("#index" is added to the name). Nothing is changed.
     */
    bool setIndex( const int col,
                   const int row,
                   const int index );

    /*!
      \brief set the index number of the cell that contains the point
      \param pos the point on the field
      \param index the index number, or NO_INDEX to remove it
      \return false if the point is out of the grid. See the other setIndex().
     */
    bool setIndex( const Vector2D & pos,
                   const int index );

    /*!
      \brief get the index number of the cell
      \param col the column number from 0
      \param row the row number from 0
      \return the index number. NO_INDEX if the cell does not have it or is out of the grid.
     */
    int index( const int col,
               const int row ) const
      {
          return ( contains( col, row ) && ! M_indexes.empty()
                   ? M_indexes[ static_cast< std::size_t >( row ) * M_cols + col ]
                   : NO_INDEX );
      }

    /*!
      \brief get the index number of the cell that contains the point
      \param pos the point on the field
      \return the index number. NO_INDEX if the cell does not have it or the point is out of the grid.
     */
    int index( const Vector2D & pos ) const;

    /*!
      \brief check if any cell has an index number
      \return checked result
     */
    bool hasIndex() const;

    /*!
      \brief make the text of the values. The index numbers are not included.
      \param precision how finely the values are written
      \return the text without a newline character. empty if the heatmap is invalid.
     */
    std::string encode( const Precision & precision = Precision() ) const;

    /*!
      \brief make the text of the index numbers as another heatmap, whose name has "#index" at the end.
      It must be written just after the text of the values.
      \return the text without a newline character. empty if no cell has an index number.
     */
    std::string encodeIndex() const;

    /*!
      \brief read the text made by encode() or encodeIndex(). No exception is thrown for broken text.
      \param text the text from the name to the data. The spaces and the newline character at the end are ignored.
      \param error the reason of the failure, if it is not nullptr
      \return the heatmap. std::nullopt if the text is broken.
     */
    static
    std::optional< Heatmap > parse( const std::string_view text,
                                    std::string * error = nullptr );

    /*!
      \brief read only the header of the text. The data are not checked, so this is fast for long text.
      \param text the text from the name to the data
      \param error the reason of the failure, if it is not nullptr
      \return the items other than the data. std::nullopt if the header is broken.
     */
    static
    std::optional< Header > parse_header( const std::string_view text,
                                          std::string * error = nullptr );

    /*!
      \brief check if the name is that of the index numbers of the cells
      \param name the name of the heatmap
      \return true if the name ends with "#index"
     */
    static
    bool is_index_name( const std::string_view name );

    /*!
      \brief take the index numbers from the heatmap read from the text made by encodeIndex().
      The current index numbers are replaced.
      \param index_map the heatmap that has the index numbers as its values
      \return false if the name or the grid is not for this heatmap. Nothing is changed.
     */
    bool takeIndex( const Heatmap & index_map );

private:

    /*!
      \brief check if the cell is in the grid
      \param col the column number
      \param row the row number
      \return checked result
     */
    bool contains( const int col,
                   const int row ) const
      {
          return 0 <= col && col < M_cols
              && 0 <= row && row < M_rows;
      }

};

}

#endif
