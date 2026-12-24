/*
 * ti/snapshot.c
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <assert.h>
#include <ctype.h>
#include <stdlib.h>
#include <ti.h>
#include <ti/archfile.h>
#include <ti/changes.h>
#include <ti/cpkg.h>
#include <ti/cpkg.inline.h>
#include <unistd.h>
#include <util/fx.h>
#include <util/logger.h>
#include <util/util.h>



static const char *snapshots__path = "snapshots/";


static char *schapshots__get_path(void)
{
    if (!archive->path)
        archive->path = fx_path_join(ti.cfg->storage_path, archive__path);

    return archive->path;
}