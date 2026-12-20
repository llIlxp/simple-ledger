#include "database.h"
#include "export.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void add(Database *db, const char *date, const char *member, int type,
                const char *category, int64_t cents, const char *note)
{
    Record r = {0};
    strcpy(r.date, date);
    strcpy(r.member, member);
    r.type = type;
    strcpy(r.category, category);
    r.cents = cents;
    strcpy(r.note, note);
    assert(db_save(db, &r, 0));
}

static void expect_file(const char *path, const char *expected)
{
    FILE *fp = fopen(path, "rb");
    assert(fp);
    for (; *expected; ++expected)
        assert(fgetc(fp) == (unsigned char)*expected);
    assert(fgetc(fp) == EOF && !ferror(fp));
    assert(fclose(fp) == 0);
}

#define HEADER "\xEF\xBB\xBFid,date,member,type,category,amount,note\n"
#define DECEMBER_ROWS "2,2026-12-02,小红,0,餐饮,20.25,\"午餐\n聚餐\"\n" \
                      "1,2026-12-01,\"小明,Test\",1,工资,100.50,\"月薪\"\"奖金\"\"\"\n"

int main(void)
{
    Database db;
    Filter f = {0};
    char err[256];
    char badpath[512];
    const char *csv = "build/test_export.csv";

    remove("build/test_export.db");
    remove(csv);
    assert(db_open(&db, "build/test_export.db"));
    add(&db, "2026-12-01", "小明,Test", 1, "工资", 10050, "月薪\"奖金\"");
    add(&db, "2026-12-02", "小红", 0, "餐饮", 2025, "午餐\n聚餐");
    add(&db, "2026-11-30", "家庭共同", 0, "交通", 350, "地铁");

    f.type = -1;
    strcpy(f.start, "2026-12-01");
    strcpy(f.end, "2026-12-31");
    assert(export_csv(&db, &f, csv, err, sizeof err));

    expect_file(csv, HEADER DECEMBER_ROWS);

#ifdef _WIN32
    /* Verify the actual Windows filename independently of the ANSI code page. */
    assert(export_csv(&db, &f, "build/test_账本.csv", err, sizeof err));
    assert(_wremove(L"build/test_账本.csv") == 0);
#endif

    /* Overwrite must succeed and keep only the matching rows. */
    memset(&f, 0, sizeof f);
    f.type = -1;
    assert(export_csv(&db, &f, csv, err, sizeof err));
    expect_file(csv, HEADER DECEMBER_ROWS "3,2026-11-30,家庭共同,0,交通,3.50,地铁\n");

    /* A bad path must fail cleanly and report why, never claim success. */
    strcpy(badpath, "no_such_dir_xyz/out.csv");
    assert(!export_csv(&db, &f, badpath, err, sizeof err));
    assert(err[0] != 0);

    /* Empty result still writes a valid header-only file. */
    memset(&f, 0, sizeof f);
    f.type = -1;
    strcpy(f.start, "1999-01-01");
    strcpy(f.end, "1999-01-31");
    assert(export_csv(&db, &f, csv, err, sizeof err));
    expect_file(csv, HEADER);

    /* A collision must preserve both files. */
    const char *collision = "build/test_export.csv.tmp";
    FILE *sentinel = fopen(collision, "wbx");
    assert(sentinel);
    assert(fputs("keep", sentinel) >= 0);
    assert(fclose(sentinel) == 0);
    memset(&f, 0, sizeof f);
    f.type = -1;
    assert(!export_csv(&db, &f, csv, err, sizeof err));
    assert(strstr(err, "临时文件已存在"));
    expect_file(csv, HEADER);
    expect_file(collision, "keep");

    db_close(&db);
    remove("build/test_export.db");
    remove(csv);
    assert(remove(collision) == 0);
    puts("test_export OK");
    return 0;
}
