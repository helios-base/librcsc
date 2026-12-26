// -*-c++-*-

/*!
  \file logger.cpp
  \brief Logger class Source File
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

#include "logger.h"

#include <rcsc/game_time.h>

#include <string>
#include <iostream>
#include <cstdio>
#include <cstdarg>
#include <cstring>

namespace rcsc {

namespace  {

//! buffer size for the log message.
#define G_BUFFER_SIZE 2048

//! temporary buffer
char g_buffer[G_BUFFER_SIZE];

//! main buffer
std::string g_str;

//! the main buffer is flushed if it becomes longer than this
const std::size_t FLUSH_LENGTH = 8192 * 3;

//! true after the warning of an invalid heatmap, which is shown only once
bool g_invalid_heatmap_warned = false;

}

//! global variable
Logger dlog;

/*-------------------------------------------------------------------*/
/*!

 */
Logger::Logger()
    : M_time( nullptr ),
      M_fout( nullptr ),
      M_flags( 0 ),
      M_start_time( -1 ),
      M_end_time( 99999999 )
{
    g_str.reserve( 8192 * 4 );
    std::strcpy( g_buffer, "" );
}

/*-------------------------------------------------------------------*/
/*!

 */
Logger::~Logger()
{
    close();
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::setLogFlag( const GameTime * time,
                    const std::int32_t level,
                    const bool on )
{
    M_time = time;

    if ( on )
    {
        M_flags |= level;
    }
    else
    {
        M_flags &= ~level;
    }
}

/*-------------------------------------------------------------------*/
void
Logger::setTimeRange( const int start_time,
                      const int end_time )
{
    M_start_time = start_time;
    M_end_time = end_time;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::close()
{
    if ( M_fout )
    {
        flush();
        if ( M_fout != stdout
             && M_fout != stderr )
        {
            fclose( M_fout );
        }
        M_fout = nullptr;
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::open( const std::string & filepath )
{
    close();

    M_fout = std::fopen( filepath.c_str(), "w" );
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::openStandardOutput()
{
    close();

    M_fout = stdout;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::openStandardError()
{
    close();

    M_fout = stderr;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::flush()
{
    if ( M_fout && g_str.length() > 0 )
    {
        fputs( g_str.c_str(), M_fout );
        //fwrite( g_str.c_str(), sizeof( char ), g_str.length(), M_fout );
        fflush( M_fout );
    }
    g_str.erase();
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::clear()
{
    g_str.erase();
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addText( const std::int32_t level,
                 const char * msg,
                 ... )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        va_list argp;
        va_start( argp, msg );
        vsnprintf( g_buffer, G_BUFFER_SIZE, msg, argp );
        va_end( argp );

        char header[32];
        snprintf( header, 32, "%d,%d %d M ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level );

        g_str += header;
        g_str += g_buffer;
        g_str += '\n';
        if ( FLUSH_LENGTH < g_str.length() )
        {
            flush();
        }
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addPoint( const std::int32_t level,
                  const double x,
                  const double y,
                  const char * color )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d p %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x, y );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addPoint( const std::int32_t level,
                  const double x,
                  const double y,
                  const int r, const int g, const int b )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d p %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x, y,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addLine( const std::int32_t level,
                 const double x1,
                 const double y1,
                 const double x2,
                 const double y2,
                 const char * color )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d l %.4f %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x1, y1, x2, y2 );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addLine( const std::int32_t level,
                 const double x1,
                 const double y1,
                 const double x2,
                 const double y2,
                 const int r, const int g, const int b )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d l %.4f %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x1, y1, x2, y2,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addArc( const std::int32_t level,
                const double x,
                const double y,
                const double radius,
                const AngleDeg & start_angle,
                const double span_angle,
                const char * color )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d a %.4f %.4f %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x, y, radius, start_angle.degree(), span_angle );
        g_str += msg;

        if ( color )
        {
            g_str += color;
        }

        g_str += '\n';
    }
}


/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addArc( const std::int32_t level,
                const double x,
                const double y,
                const double radius,
                const AngleDeg & start_angle,
                const double span_angle,
                const int r, const int g, const int b )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d a %.4f %.4f %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x, y, radius, start_angle.degree(), span_angle,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addCircle( const std::int32_t level,
                   const double x,
                   const double y,
                   const double radius,
                   const char * color,
                   const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'C' : 'c' ),
                  x, y, radius );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addCircle( const std::int32_t level,
                   const double x,
                   const double y,
                   const double radius,
                   const int r, const int g, const int b,
                   const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'C' : 'c' ),
                  x, y, radius,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addTriangle( const std::int32_t level,
                     const double x1,
                     const double y1,
                     const double x2,
                     const double y2,
                     const double x3,
                     const double y3,
                     const char * color,
                     const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'T' : 't' ),
                  x1, y1, x2, y2, x3, y3 );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addTriangle( const std::int32_t level,
                     const double x1,
                     const double y1,
                     const double x2,
                     const double y2,
                     const double x3,
                     const double y3,
                     const int r, const int g, const int b,
                     const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'T' : 't' ),
                  x1, y1, x2, y2, x3, y3,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addRect( const std::int32_t level,
                 const double left,
                 const double top,
                 const double length,
                 const double width,
                 const char * color,
                 const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'R' : 'r' ),
                  left, top, length, width );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addRect( const std::int32_t level,
                 const double left,
                 const double top,
                 const double length,
                 const double width,
                 const int r, const int g, const int b,
                 const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'R' : 'r' ),
                  left, top, length, width,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addSector( const std::int32_t level,
                   const double x,
                   const double y,
                   const double min_radius,
                   const double max_radius,
                   const AngleDeg & start_angle,
                   const double span_angle,
                   const char * color,
                   const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'S' : 's' ),
                  x, y, min_radius, max_radius,
                  start_angle.degree(), span_angle );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addSector( const std::int32_t level,
                   const double x,
                   const double y,
                   const double min_radius,
                   const double max_radius,
                   const AngleDeg & start_angle,
                   const double span_angle,
                   const int r, const int g, const int b,
                   const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'S' : 's' ),
                  x, y, min_radius, max_radius,
                  start_angle.degree(), span_angle,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addSector( const std::int32_t level,
                   const Sector2D & sector,
                   const char * color,
                   const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        double span_angle = ( sector.angleLeftStart().isLeftOf( sector.angleRightEnd() )
                              ? ( sector.angleLeftStart() - sector.angleRightEnd() ).abs()
                              : 360.0 - ( sector.angleLeftStart() - sector.angleRightEnd() ).abs() );
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'S' : 's' ),
                  sector.center().x, sector.center().y,
                  sector.radiusMin(), sector.radiusMax(),
                  sector.angleLeftStart().degree(), span_angle );
        g_str += msg;
        if ( color )
        {
            g_str += color;
        }
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addSector( const std::int32_t level,
                   const Sector2D & sector,
                   const int r, const int g, const int b,
                   const bool fill )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char msg[128];
        double span_angle = ( sector.angleLeftStart().isLeftOf( sector.angleRightEnd() )
                              ? ( sector.angleLeftStart() - sector.angleRightEnd() ).abs()
                              : 360.0 - ( sector.angleLeftStart() - sector.angleRightEnd() ).abs() );
        snprintf( msg, 128, "%d,%d %d %c %.4f %.4f %.4f %.4f %.4f %.4f #%02x%02x%02x",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  ( fill ? 'S' : 's' ),
                  sector.center().x, sector.center().y,
                  sector.radiusMin(), sector.radiusMax(),
                  sector.angleLeftStart().degree(), span_angle,
                  r, g, b );
        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addMessage( const std::int32_t level,
                    const double x,
                    const double y,
                    const char * msg,
                    const char * color )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char header[128];
        snprintf( header, 128, "%d,%d %d m %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x, y );
        g_str += header;

        if ( color )
        {
            g_str += "(c ";
            g_str += color;
            g_str += ") ";
        }

        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addMessage( const std::int32_t level,
                    const double x,
                    const double y,
                    const char * msg,
                    const int r, const int g, const int b )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        char header[128];
        snprintf( header, 128, "%d,%d %d m %.4f %.4f ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level,
                  x, y );
        g_str += header;

        char col[8];
        snprintf( col, 8, "#%02x%02x%02x", r, g, b );
        g_str += "(c ";
        g_str += col;
        g_str += ") ";

        g_str += msg;
        g_str += '\n';
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
Logger::addHeatmap( const std::int32_t level,
                    const Heatmap & heatmap,
                    const Heatmap::Precision & precision )
{
    if ( M_fout
         && M_time
         && ( level & M_flags )
         && M_start_time <= M_time->cycle()
         && M_time->cycle() <= M_end_time )
    {
        if ( ! heatmap.isValid() )
        {
            // an invalid heatmap does not have its name
            if ( ! g_invalid_heatmap_warned )
            {
                g_invalid_heatmap_warned = true;
                std::cerr << "Logger: a heatmap is not written, because its name or grid is illegal. (time="
                          << M_time->cycle() << ',' << M_time->stopped()
                          << " level=" << level
                          << ") This warning is shown only once." << std::endl;
            }
            return;
        }

        char header[64];
        snprintf( header, 64, "%d,%d %d h ",
                  M_time->cycle(),
                  M_time->stopped(),
                  level );

        g_str += header;
        g_str += heatmap.encode( precision );
        g_str += '\n';

        // must be just after the values
        if ( heatmap.hasIndex() )
        {
            g_str += header;
            g_str += heatmap.encodeIndex();
            g_str += '\n';
        }

        if ( FLUSH_LENGTH < g_str.length() )
        {
            flush();
        }
    }
}

}
