#ifndef DATABASE_H
#define DATABASE_H
#include "record.h"
#include "sqlite3.h"
/* Database connection and diagnostic storage owned by the caller.
 * Functions returning int use 1 for success and 0 for failure.
 * Read error after failure; successful calls do not clear old messages.
 * Except for visitor context, pointer arguments must not be NULL.
 * e.g. Database db = {0};
 */
typedef struct
{
    sqlite3 *handle; /* SQLite connection; managed by db_open/db_close. */
    char error[256]; /* NUL-terminated diagnostic, possibly truncated. */
} Database;

/* Called once per matching record by db_list.
 * The record pointer is valid only during the callback; copy it if needed.
 * context is passed through unchanged and may be NULL.
 * Return nonzero to continue, or 0 to make db_list fail (not a normal stop).
 * e.g. A counting callback can increment *(int *)context and return 1.
 */
typedef int (*RecordVisitor)(const Record *, void *);

/* Open/create the SQLite file and initialize the table and date index.
 * path is UTF-8; its parent directory must already exist.
 * Do not call on an already-open Database: initialization resets its fields.
 * Call db_close even when opening fails, to release any allocated handle.
 * e.g. int ok = db_open(&db, "data/ledger.db");
 */
int db_open(Database *db, const char *path);

void db_close(Database *db);

/* Visit records in date-descending, then ID-descending order.
 * Date bounds are inclusive; member/category use exact matching and keyword
 * is a literal, case-sensitive substring of note (no SQL wildcards).
 * Empty filter strings disable those restrictions; type -1 includes both types.
 * Returns 1 even if no records match; invalid filters, SQL errors, or a visitor
 * returning 0 cause failure. Earlier callback effects are not undone.
 * e.g. Filter f = {0}; f.type = -1;
 *      int ok = db_list(&db, &f, count_record, &count);
 *      count_record must implement RecordVisitor; count is an initialized int.
 */
int db_list(Database *db, const Filter *f, RecordVisitor visitor, void *context);

/* Fetch one record by ID into caller-owned storage.
 * Returns 0 if the ID does not exist or a database error occurs; in either
 * case, the output record is left unchanged.
 * e.g. Record r; int ok = db_get(&db, 42, &r);
 */
int db_get(Database *db, int64_t id, Record *r);

/* Validate and save a record in a transaction; failed mutations roll back.
 * update == 0 inserts: r->id is ignored and SQLite assigns an ID.
 * update != 0 replaces all editable fields of the row identified by r->id;
 * a missing ID is a failure. The input record is never changed, so an insert
 * does not write the generated ID back into r.
 * e.g. For a fully populated valid Record r: db_save(&db, &r, 0).
 *      After db_get succeeds: r.cents = 1250; db_save(&db, &r, 1).
 */
int db_save(Database *db, const Record *r, int update);

/* Soft-delete one row by ID in a transaction; a missing ID is a failure.
 * This function does not prompt: the caller must obtain confirmation first.
 * e.g. After explicit confirmation: int ok = db_delete(&db, 42);
 */
int db_delete(Database *db, int64_t id);
/* Only these operations access records in the recycle bin. */
int db_list_deleted(Database *db, RecordVisitor visitor, void *context);
int db_restore(Database *db, int64_t id);
#endif
