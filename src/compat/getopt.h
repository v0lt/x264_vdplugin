/*****************************************************************************
 * getopt.h: getopt_long replacement for the MSVC build
 *****************************************************************************
 * Copyright (C) 2003-2017 x264vfw project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02111, USA.
 *****************************************************************************/

#ifndef X264VFW_COMPAT_GETOPT_H
#define X264VFW_COMPAT_GETOPT_H

#ifdef __cplusplus
extern "C" {
#endif

struct option
{
    const char *name;
    int has_arg;
    int *flag;
    int val;
};

#define no_argument        0
#define required_argument  1
#define optional_argument  2

extern char *optarg;
extern int optind;
extern int opterr; /* kept for interface compatibility, no messages are printed */
extern int optopt;

int getopt(int argc, char **argv, const char *optstring);

int getopt_long(int argc, char **argv, const char *optstring,
                const struct option *longopts, int *longindex);

#ifdef __cplusplus
}
#endif

#endif
