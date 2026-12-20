#include "report.h"
#include <assert.h>
#include <string.h>

static void add(Database *db, const char *date, const char *category, int64_t cents, int type)
{
    Record r = {.member = "小明", .type = type, .cents = cents};
    strcpy(r.date, date);
    strcpy(r.category, category);
    assert(db_save(db, &r, 0));
}

int main(void)
{
    Database db;
    Filter f = {.type = -1};
    Report s;
    assert(db_open(&db, ":memory:"));
    for (int i = 0; i < 2; i++)
    {
        assert(report_collect(&db, &f, 1, &s));
        assert(!s.count && !s.category_total);
        report_free(&s);
        if (!i)
            add(&db, "2026-12-01", "工资", 500, 1);
    }

    const char label[] = "家庭日常生活用品及公共交通费用";
    add(&db, "2026-12-01", label, 1, 0);
    add(&db, "2026-12-31", label, 3, 0);
    assert(report_collect(&db, &f, 1, &s));
    assert(s.count == 1 && s.category_total == 4 && s.rows[0].percent_tenths == 1000);
    assert(!strcmp(s.rows[0].key, label));
    report_free(&s);

    add(&db, "2026-12-31", "A", 1, 0);
    add(&db, "2026-12-31", "B", 1, 0);
    for (int mode = 0; mode <= 3; mode++)
    {
        assert(report_collect(&db, &f, mode, &s));
        if (mode == 1)
        {
            assert(s.count == 3 && s.category_total == 6);
            assert(s.rows[0].expense == 4 && s.rows[0].percent_tenths == 667);
            assert(!strcmp(s.rows[1].key, "A") && !strcmp(s.rows[2].key, "B"));
            assert(s.rows[1].percent_tenths == 167 && s.rows[2].percent_tenths == 167);
        }
        else
        {
            assert(s.count == 1 && s.rows[0].income == 500 && s.rows[0].expense == 6);
            assert(!strcmp(s.rows[0].key, mode == 0 ? "合计" : mode == 2 ? "2026-12" : "小明"));
        }
        report_free(&s);
    }

    add(&db, "2027-01-01", "C", 1, 0);
    add(&db, "2027-01-01", "D", 1999, 0);
    strcpy(f.start, "2027-01-01");
    strcpy(f.end, f.start);
    assert(report_collect(&db, &f, 1, &s));
    assert(s.category_total == 2000 && s.rows[1].percent_tenths == 1);
    report_free(&s);

    add(&db, "2027-02-01", "大额", INT64_MAX - 1, 0);
    add(&db, "2027-02-02", "小额", 1, 0);
    strcpy(f.start, "2027-02-01");
    strcpy(f.end, "2027-02-02");
    assert(report_collect(&db, &f, 1, &s));
    assert(s.category_total == INT64_MAX && s.rows[0].percent_tenths == 1000);
    assert(s.rows[1].expense == 1 && !s.rows[1].percent_tenths);
    report_free(&s);
    add(&db, f.end, "其他", 1, 0);
    assert(!report_collect(&db, &f, 1, &s));
    assert(!s.rows && !s.count && !s.category_total && strstr(db.error, "溢出"));
    strcpy(f.start, "2026-12-01");
    strcpy(f.end, "2026-12-31");
    assert(report_collect(&db, &f, 1, &s) && s.category_total == 6);
    report_free(&s);
    db_close(&db);
    return 0;
}
