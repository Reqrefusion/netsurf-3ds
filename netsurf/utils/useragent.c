/*
 * Copyright 2007 Daniel Silverstone <dsilvers@digital-scurf.org>
 * Copyright 2007 Rob Kendrick <rjek@netsurf-browser.org>
 *
 * This file is part of NetSurf, http://www.netsurf-browser.org/
 *
 * NetSurf is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 2 of the License.
 *
 * NetSurf is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#include "utils/config.h"
#include "utils/utsname.h"
#include "desktop/version.h"
#include "utils/log.h"
#include "utils/useragent.h"

static const char *core_user_agent_string = NULL;
static bool user_agent_mobile = true;

#ifndef NETSURF_UA_FORMAT_STRING
#define NETSURF_UA_FORMAT_STRING "Mozilla/5.0 (%s) NetSurf/%d.%d"
#endif

/*
 * The New 3DS Internet Browser identifies itself with this UA.  Using the
 * same token improves compatibility with sites that gate HTML5 video on the
 * NintendoBrowser/NetFront strings.  Derived from the EUR 1.12.10178 build.
 */
#ifdef __3DS__
#define NETSURF_UA_3DS \
	"Mozilla/5.0 (New Nintendo 3DS like iPhone) AppleWebKit/536.30 " \
	"(KHTML, like Gecko) NX/3.0.0.5.24 Mobile NintendoBrowser/1.12.10178.EU"
#define NETSURF_UA_3DS_DESKTOP \
	"Mozilla/5.0 (New Nintendo 3DS like iPhone) AppleWebKit/536.30 " \
	"(KHTML, like Gecko) NX/3.0.0.5.24 NintendoBrowser/1.12.10178.EU"
#endif

/**
 * Prepare core_user_agent_string with a string suitable for use as a
 * user agent in HTTP requests.
 */
static void
user_agent_build_string(void)
{
#ifdef __3DS__
        char *ua_string = strdup(user_agent_mobile ? NETSURF_UA_3DS :
                NETSURF_UA_3DS_DESKTOP);

        if (ua_string == NULL)
                return;
        core_user_agent_string = ua_string;
        NSLOG(netsurf, INFO, "Built user agent \"%s\"",
              core_user_agent_string);
        return;
#else
        struct utsname un;
        const char *sysname = "Unknown";
        char *ua_string;
        int len;

        if (uname(&un) >= 0) {
                sysname = un.sysname;
                if (strcmp(sysname, "Linux") == 0) {
			/* Force desktop, not mobile */
                        sysname = "X11; Linux";
                }
        }

        len = snprintf(NULL, 0, NETSURF_UA_FORMAT_STRING,
                       sysname,
                       netsurf_version_major,
                       netsurf_version_minor);
        ua_string = malloc(len + 1);
        if (!ua_string) {
                /** \todo this needs handling better */
                return;
        }
        snprintf(ua_string, len + 1,
                 NETSURF_UA_FORMAT_STRING,
                 sysname,
                 netsurf_version_major,
                 netsurf_version_minor);

        core_user_agent_string = ua_string;

        NSLOG(netsurf, INFO, "Built user agent \"%s\"",
              core_user_agent_string);
#endif
}

/* This is a function so that later we can override it trivially */
const char *
user_agent_string(void)
{
        if (core_user_agent_string == NULL)
                user_agent_build_string();
	return core_user_agent_string;
}

/* Public API documented in useragent.h */
void
free_user_agent_string(void)
{
	if (core_user_agent_string != NULL) {
		/* Nasty cast because we need to de-const it to free it */
		free((void *)core_user_agent_string);
		core_user_agent_string = NULL;
	}
}

void
user_agent_set_mobile(bool mobile)
{
	if (user_agent_mobile == mobile)
		return;
	user_agent_mobile = mobile;
	free_user_agent_string();
}

/* Exported interface documented in useragent.h. */
bool user_agent_is_mobile(void)
{
	return user_agent_mobile;
}
