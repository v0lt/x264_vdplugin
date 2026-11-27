/*****************************************************************************
 * getopt.c: getopt_long replacement for the MSVC build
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

/* A small self-contained clone of the glibc getopt_long() that covers the
 * subset of behaviour x264vfw relies on:
 *   - long options given as --name or --name=value, matched exactly or by a
 *     unique prefix
 *   - short options with required (':' ) or optional ('::') arguments, including
 *     clustered ones (-abc value)
 *   - optind reset by assigning 0
 *   - silently ignores anything that is not an option, prints nothing on error
 */

#include <string.h>

#include "getopt.h"

char *optarg = NULL;
int optind = 1;
int opterr = 1;
int optopt = 0;

/* Index of the next option letter inside the current short option cluster,
 * 0 when the whole argument has been consumed. */
static int cluster_pos = 0;

static void getopt_reset(void)
{
    optind = 1;
    cluster_pos = 0;
    optarg = NULL;
    optopt = 0;
}

/* Returns the optstring entry for the letter c, or NULL when c is unknown.
 * *has_arg receives the argument requirement of the option. */
static const char *short_option_find(const char *optstring, int c, int *has_arg)
{
    const char *p;

    *has_arg = no_argument;

    if (!optstring)
        return NULL;

    for (p = optstring; *p; p++)
    {
        if (*p == c)
        {
            if (p[1] == ':')
                *has_arg = p[2] == ':' ? optional_argument : required_argument;
            return p;
        }
    }

    return NULL;
}

/* Matches a long option name (optionally abbreviated).
 * Returns the index of the option, -1 when nothing matches, -2 when the
 * abbreviation is ambiguous. */
static int long_option_find(const struct option *longopts, const char *name, size_t name_size)
{
    int index = -1;
    int matches = 0;
    int i;

    if (!longopts)
        return -1;

    for (i = 0; longopts[i].name; i++)
    {
        const char *opt_name = longopts[i].name;
        size_t opt_size = strlen(opt_name);

        if (opt_size == name_size && !strncmp(opt_name, name, name_size))
            return i; /* exact match wins over abbreviations */

        if (name_size < opt_size && !strncmp(opt_name, name, name_size))
        {
            if (!matches)
                index = i;
            matches++;
        }
    }

    if (matches > 1)
        return -2;

    return matches ? index : -1;
}

int getopt_long(int argc, char **argv, const char *optstring,
                const struct option *longopts, int *longindex)
{
    if (longindex)
        *longindex = -1;

    /* glibc initializes its internals when optind is assigned 0 */
    if (optind <= 0)
        getopt_reset();

    optarg = NULL;
    optopt = 0;

    while (optind < argc)
    {
        char *token = argv[optind];

        if (!cluster_pos)
        {
            /* a new argument, options start with '-' */
            if (token[0] != '-' || !token[1])
            {
                optind++; /* plain word, skipped like a non-option argument */
                continue;
            }

            if (token[1] == '-')
            {
                char *name = token + 2;
                char *sep = strchr(name, '=');
                int option_index;
                const struct option *opt;

                if (!name[0]) /* "--" terminates option parsing */
                {
                    optind++;
                    return -1;
                }

                if (!longopts)
                {
                    optind++;
                    return '?';
                }

                option_index = long_option_find(longopts, name, sep ? (size_t)(sep - name) : strlen(name));

                if (option_index < 0)
                {
                    optind++;
                    return '?'; /* unknown or ambiguous option */
                }

                opt = &longopts[option_index];

                if (longindex)
                    *longindex = option_index;

                if (opt->has_arg == required_argument)
                {
                    if (sep)
                        optarg = sep + 1;
                    else if (optind + 1 < argc)
                        optarg = argv[++optind];
                    else
                    {
                        optind++;
                        return '?'; /* option requires an argument */
                    }
                }
                else if (opt->has_arg == optional_argument)
                    optarg = sep ? sep + 1 : NULL;
                else if (sep)
                {
                    optind++;
                    return '?'; /* option takes no argument */
                }

                optind++;

                if (opt->flag)
                {
                    *opt->flag = opt->val;
                    return 0;
                }

                return opt->val;
            }

            cluster_pos = 1; /* start of a short option cluster */
        }

        {
            int c = token[cluster_pos];
            int has_arg = no_argument;
            char *rest = token + cluster_pos + 1;

            if (!short_option_find(optstring, c, &has_arg))
            {
                optopt = c;
                cluster_pos = 0;
                optind++;
                return '?'; /* unknown option */
            }

            if (has_arg != no_argument)
            {
                if (*rest)
                    optarg = rest;
                else if (optind + 1 < argc)
                    optarg = argv[optind + 1];
                else if (has_arg == optional_argument)
                    optarg = NULL;
                else
                {
                    optopt = c;
                    cluster_pos = 0;
                    optind++;
                    return '?'; /* option requires an argument */
                }

                cluster_pos = 0;
                optind++;
                return c;
            }

            /* no argument: keep parsing the rest of the cluster */
            cluster_pos++;
            if (!token[cluster_pos])
            {
                cluster_pos = 0;
                optind++;
            }

            return c;
        }
    }

    return -1;
}

int getopt(int argc, char **argv, const char *optstring)
{
    return getopt_long(argc, argv, optstring, NULL, NULL);
}
