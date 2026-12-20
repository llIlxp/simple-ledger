#include "database.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
static int count(const Record *r,void *p) { (void)r; ++*(int *)p; return 1; }
static int check_boundary(const Record *r, void *context)
{
    int *index = context;
    const char *expected[] = {"2024-02-29", "2024-02-01"};
    assert(*index < 2 && !strcmp(r->date, expected[*index]));
    ++*index;
    return 1;
}

static void test_month_query(void)
{
    Database db;
    assert(db_open(&db, ":memory:"));
    Record rows[] = {
        {0, "2024-01-31", "A", "food", "100%", 0, 1},
        {0, "2024-02-01", "A", "food", "100%", 0, 1},
        {0, "2024-02-29", "A", "food", "100%", 0, 1},
        {0, "2024-03-01", "A", "food", "100%", 0, 1},
        {0, "2024-02-15", "B", "food", "100%", 0, 1},
        {0, "2024-02-15", "A", "food", "100%", 1, 1},
        {0, "2024-02-15", "A", "rent", "100%", 0, 1},
        {0, "2024-02-15", "A", "food", "1000", 0, 1}
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++)
        assert(db_save(&db, &rows[i], 0));
    Filter f = {.member = "A", .category = "food", .keyword = "%", .type = 0};
    int n = 0;
    assert(filter_month(&f, "2024-02", 0));
    assert(db_list(&db, &f, check_boundary, &n) && n == 2);
    db_close(&db);
}

int main(void) {
 test_month_query();
 Database db; Record r={0},found; Filter f={0}; int n=0; f.type=-1;
 remove("build/test.db"); assert(db_open(&db,"build/test.db"));
 strcpy(r.date,"2026-12-05"); strcpy(r.member,"小明' OR 1=1"); strcpy(r.category,"餐饮"); strcpy(r.note,"午餐100%"); r.cents=1234;
 assert(db_save(&db,&r,0)); db_close(&db); assert(db_open(&db,"build/test.db")); assert(db_get(&db,1,&found)); assert(found.cents==1234&&!strcmp(found.member,r.member));
 found.cents=4321; assert(db_save(&db,&found,1)); assert(db_list(&db,&f,count,&n)&&n==1);
 const char *invalid_members[] = {"   ", "　", "name\n", "name\t"};
 for (size_t i=0; i<sizeof invalid_members/sizeof invalid_members[0]; ++i) {
  Record invalid=found; strcpy(invalid.member,invalid_members[i]);
  assert(!db_save(&db,&invalid,0)); assert(!db_save(&db,&invalid,1));
  assert(sqlite3_get_autocommit(db.handle));
  assert(db_get(&db,1,&found)); assert(!strcmp(found.member,r.member)&&found.cents==4321);
  n=0; assert(db_list(&db,&f,count,&n)&&n==1);
 }
 strcpy(f.start,r.date); strcpy(f.end,r.date); strcpy(f.keyword,"100%"); strcpy(f.member,r.member); strcpy(f.category,r.category); f.type=0; n=0; assert(db_list(&db,&f,count,&n)&&n==1);
 strcpy(f.member,"不存在"); n=0; assert(db_list(&db,&f,count,&n)&&n==0);
 assert(sqlite3_exec(db.handle,"CREATE TRIGGER reject_update BEFORE UPDATE ON records BEGIN SELECT RAISE(ABORT,'test'); END",0,0,0)==SQLITE_OK);
 found.cents=9999; assert(!db_save(&db,&found,1)); assert(sqlite3_get_autocommit(db.handle)); assert(db_get(&db,1,&found)&&found.cents==4321);
 assert(db_delete(&db,1)); assert(!db_delete(&db,1));
 assert(sqlite3_exec(db.handle,"WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n WHERE x<10000) INSERT INTO records(date,member_name,record_type,category,amount_cents,note) SELECT '2026-12-05','test',0,'food',100,'' FROM n",0,0,0)==SQLITE_OK);
 memset(&f,0,sizeof f); f.type=-1; n=0; clock_t start=clock(); assert(db_list(&db,&f,count,&n)&&n==10000); printf("10000 records: %.3f seconds\n",(double)(clock()-start)/CLOCKS_PER_SEC);
 db_close(&db); remove("build/test.db"); return 0;
}
