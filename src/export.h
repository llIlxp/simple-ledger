#ifndef EXPORT_H
#define EXPORT_H
#include "database.h"
#include <stddef.h>
/* Export records matching filter to a UTF-8 CSV file with a BOM.
 * Returns 1 on success, 0 on failure; on failure a diagnostic is written to
 * error (when error is not NULL). The file is written to a temporary path and
 * renamed into place only after a successful write, so a failed export leaves
 * an existing file untouched. Overwrite is allowed; callers should confirm.
 * db, filter and path must not be NULL. error may be NULL.
 */
int export_csv(Database *db, const Filter *filter, const char *path, char *error, size_t error_size);
#endif
