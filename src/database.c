#include "database.h"
#include <stdio.h>
#include <string.h>
static int error(Database *db)
{
    snprintf(db->error, sizeof db->error, "数据库错误：%s", sqlite3_errmsg(db->handle));
    return 0;
}

static int execute(Database *db, const char *sql) { return sqlite3_exec(db->handle, sql, 0, 0, 0) == SQLITE_OK ? 1 : error(db); }

int db_open(Database *db, const char *path)
{
    memset(db, 0, sizeof *db);
    if (sqlite3_open(path, &db->handle) != SQLITE_OK)
        return error(db);
    sqlite3_busy_timeout(db->handle, 3000);
    if (!execute(db, "CREATE TABLE IF NOT EXISTS records(id INTEGER PRIMARY KEY,date TEXT NOT NULL,member_name TEXT NOT NULL,record_type INTEGER NOT NULL CHECK(record_type IN(0,1)),category TEXT NOT NULL,amount_cents INTEGER NOT NULL CHECK(amount_cents>0),note TEXT,is_deleted INTEGER NOT NULL DEFAULT 0 CHECK(is_deleted IN (0,1)));CREATE INDEX IF NOT EXISTS records_date ON records(date DESC,id DESC);"))
        return 0;
    /* Existing ledgers predate the recycle bin. SQLite defaults old rows to active. */
    if (sqlite3_table_column_metadata(db->handle, NULL, "records", "is_deleted",
                                      NULL, NULL, NULL, NULL, NULL) == SQLITE_OK)
        return 1;
    return execute(db, "ALTER TABLE records ADD COLUMN is_deleted INTEGER NOT NULL DEFAULT 0 CHECK(is_deleted IN (0,1))");
}
void db_close(Database *db)
{
    if (db->handle)
        sqlite3_close(db->handle);
    db->handle = NULL;
}

static void read_record(sqlite3_stmt *s, Record *r)
{
    memset(r, 0, sizeof *r);
    r->id = sqlite3_column_int64(s, 0);
    snprintf(r->date, sizeof r->date, "%s", sqlite3_column_text(s, 1));
    snprintf(r->member, sizeof r->member, "%s", sqlite3_column_text(s, 2));
    r->type = sqlite3_column_int(s, 3);
    snprintf(r->category, sizeof r->category, "%s", sqlite3_column_text(s, 4));
    r->cents = sqlite3_column_int64(s, 5);
    const unsigned char *note = sqlite3_column_text(s, 6);
    snprintf(r->note, sizeof r->note, "%s", note ? (const char *)note : "");
}

static int list_records(Database *db, int deleted, const Filter *f, RecordVisitor visitor, void *context)
{
    sqlite3_stmt *s = NULL;
    int rc, ok = 1;
    if (!filter_valid(f))
    {
        snprintf(db->error, sizeof db->error, "筛选条件无效");
        return 0;
    }
    const char *sql = "SELECT * FROM records WHERE is_deleted=?7 AND (?1='' OR date>=?1) AND (?2='' OR date<=?2) AND (?3='' OR member_name=?3) AND (?4=-1 OR record_type=?4) AND (?5='' OR category=?5) AND (?6='' OR instr(coalesce(note,''),?6)>0) ORDER BY date DESC,id DESC";
    if (sqlite3_prepare_v2(db->handle, sql, -1, &s, NULL) != SQLITE_OK)
        return error(db);
    /* Bound values are data, even when they contain quotes or SQL fragments. */
    if (sqlite3_bind_text(s, 1, f->start, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_text(s, 2, f->end, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_text(s, 3, f->member, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_int(s, 4, f->type) != SQLITE_OK || sqlite3_bind_text(s, 5, f->category, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_text(s, 6, f->keyword, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(s, 7, deleted) != SQLITE_OK)
    {
        error(db);
        sqlite3_finalize(s);
        return 0;
    }
    while ((rc = sqlite3_step(s)) == SQLITE_ROW)
    {
        Record r;
        read_record(s, &r);
        if (!visitor(&r, context))
        {
            snprintf(db->error, sizeof db->error, "处理记录失败（内存不足或统计金额溢出）");
            ok = 0;
            break;
        }
    }
    if (ok && rc != SQLITE_DONE)
        ok = error(db);
    sqlite3_finalize(s);
    return ok;
}

int db_list(Database *db, const Filter *f, RecordVisitor visitor, void *context)
{
    return list_records(db, 0, f, visitor, context);
}

int db_list_deleted(Database *db, RecordVisitor visitor, void *context)
{
    Filter all = {.type = -1};
    return list_records(db, 1, &all, visitor, context);
}

int db_get(Database *db, int64_t id, Record *r)
{
    sqlite3_stmt *s = NULL;
    int ok = 0;
    if (sqlite3_prepare_v2(db->handle, "SELECT * FROM records WHERE id=? AND is_deleted=0", -1, &s, NULL) != SQLITE_OK)
        return error(db);
    if (sqlite3_bind_int64(s, 1, id) != SQLITE_OK)
        error(db);
    else
    {
        int rc = sqlite3_step(s);
        if (rc == SQLITE_ROW)
        {
            read_record(s, r);
            ok = 1;
        }
        else if (rc == SQLITE_DONE)
            snprintf(db->error, sizeof db->error, "记录不存在");
        else
            error(db);
    }
    sqlite3_finalize(s);
    return ok;
}
enum Mutation { ADD_RECORD, EDIT_RECORD, TRASH_RECORD, RESTORE_RECORD };
static int mutate(Database *db, const Record *r, enum Mutation mode)
{
    sqlite3_stmt *s = NULL;
    int ok = 0;
    if ((mode == ADD_RECORD || mode == EDIT_RECORD) && !record_valid(r))
    {
        snprintf(db->error, sizeof db->error, "记录无效");
        return 0;
    }

    if (!execute(db, "BEGIN IMMEDIATE"))
        return 0;

    static const char *const statements[] = {
        [ADD_RECORD] = "INSERT INTO records(date,member_name,record_type,category,amount_cents,note) VALUES(?1,?2,?3,?4,?5,?6)",
        [EDIT_RECORD] = "UPDATE records SET date=?1,member_name=?2,record_type=?3,category=?4,amount_cents=?5,note=?6 WHERE id=?7 AND is_deleted=0",
        [TRASH_RECORD] = "UPDATE records SET is_deleted=1 WHERE id=?7 AND is_deleted=0",
        [RESTORE_RECORD] = "UPDATE records SET is_deleted=0 WHERE id=?7 AND is_deleted=1"
    };
    const char *sql = statements[mode];
    if (sqlite3_prepare_v2(db->handle, sql, -1, &s, NULL) != SQLITE_OK)
        goto cleanup;
    if ((mode == ADD_RECORD || mode == EDIT_RECORD) && (sqlite3_bind_text(s, 1, r->date, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_text(s, 2, r->member, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_int(s, 3, r->type) != SQLITE_OK || sqlite3_bind_text(s, 4, r->category, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_int64(s, 5, r->cents) != SQLITE_OK || sqlite3_bind_text(s, 6, r->note, -1, SQLITE_TRANSIENT) != SQLITE_OK))
        goto cleanup;
    if (mode != ADD_RECORD && sqlite3_bind_int64(s, 7, r->id) != SQLITE_OK)
        goto cleanup;
    if (sqlite3_step(s) != SQLITE_DONE)
        goto cleanup;
    if (sqlite3_changes(db->handle) != 1)
    {
        snprintf(db->error, sizeof db->error, "%s", mode == RESTORE_RECORD ? "回收站中没有该记录" : "记录不存在");
        goto rollback;
    }
    sqlite3_finalize(s);
    s = NULL;
    if (execute(db, "COMMIT"))
        return 1;
    goto rollback;
cleanup:
    error(db);
rollback:
    /* Finalize before rollback and preserve the original error for the caller. */
    sqlite3_finalize(s);
    sqlite3_exec(db->handle, "ROLLBACK", NULL, NULL, NULL);
    return ok;
}
int db_save(Database *db, const Record *r, int update) { return mutate(db, r, update ? EDIT_RECORD : ADD_RECORD); }
int db_delete(Database *db, int64_t id)
{
    Record r = {0};
    r.id = id;
    return mutate(db, &r, TRASH_RECORD);
}

int db_restore(Database *db, int64_t id)
{
    Record r = {.id = id};
    return mutate(db, &r, RESTORE_RECORD);
}
