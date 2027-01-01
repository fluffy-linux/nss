/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
/*
 * The databases cert9.db and key4.db need SQLite, and nothing else here
 * does.  So sdb.c is in a library of its own (sqldb), which links SQLite
 * and is opened when the first such database is.
 */
#include "sdb.h"
#include "prenv.h"
#include "prlink.h"
#include "secerr.h"
#include "secport.h"
#include <stdio.h>

#define SQLDB_LIB_NAME SHLIB_PREFIX "nsssql" SHLIB_VERSION "." SHLIB_SUFFIX

/* https://uapi-group.org/specifications/specs/elf_dlopen_metadata/ */
#define NOTE "[{\"feature\":\"sql\","                                  \
             "\"description\":\"Databases of certificates and keys\"," \
             "\"priority\":\"recommended\",\"soname\":[\"" SQLDB_LIB_NAME "\"]}]"
static const struct {
    unsigned int namesz, descsz, type;
    char vendor[4];
    char json[sizeof(NOTE)];
} sqldb_note __attribute__((used, aligned(4), section(".note.dlopen"))) = {
    4, sizeof(NOTE), 0x407c0c0a, { 'F', 'D', 'O', 0 }, NOTE
};

typedef CK_RV (*OpenFunc)(const char *, const char *, const char *,
                          int, int, int, SDB **, SDB **, int *);

static PRLibrary *sqldb_lib = NULL;
static OpenFunc sqldb_open = NULL;

CK_RV
s_open(const char *directory, const char *certPrefix, const char *keyPrefix,
       int cert_version, int key_version, int flags,
       SDB **certdb, SDB **keydb, int *newInit)
{
    if (!sqldb_open) {
        PRLibSpec libSpec;
        libSpec.type = PR_LibSpec_Pathname;
        libSpec.value.pathname = SQLDB_LIB_NAME;
        sqldb_lib = PR_LoadLibraryWithFlags(libSpec, PR_LD_NOW | PR_LD_LOCAL);
        if (sqldb_lib) {
            sqldb_open = (OpenFunc)PR_FindFunctionSymbol(sqldb_lib, "s_open");
        }
        if (!sqldb_open) {
            /* (No error number of NSS says what is missing.) */
            fprintf(stderr, "NSS: databases of certificates and keys need "
                            SQLDB_LIB_NAME ", of the package nss-sql\n");
            PORT_SetError(SEC_ERROR_LIBRARY_FAILURE);
            return CKR_GENERAL_ERROR;
        }
    }
    return sqldb_open(directory, certPrefix, keyPrefix, cert_version,
                      key_version, flags, certdb, keydb, newInit);
}

CK_RV
s_shutdown(void)
{
    sqldb_open = NULL;
    if (sqldb_lib && !PR_GetEnvSecure("NSS_DISABLE_UNLOAD")) {
        PR_UnloadLibrary(sqldb_lib);
    }
    sqldb_lib = NULL;
    return CKR_OK;
}
