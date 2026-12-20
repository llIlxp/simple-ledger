#include "record.h"
#include <assert.h>
#include <string.h>
static void test_month(void)
{
    Filter f = {0};
    const struct { const char *month, *start, *end; int previous; } cases[] = {
        {"2026-01", "2026-01-01", "2026-01-31", 0},
        {"2026-02", "2026-02-01", "2026-02-28", 0},
        {"2024-02", "2024-02-01", "2024-02-29", 0},
        {"2000-02", "2000-02-01", "2000-02-29", 0},
        {"1900-02", "1900-02-01", "1900-02-28", 0},
        {"2026-01", "2025-12-01", "2025-12-31", 1},
        {"2024-03", "2024-02-01", "2024-02-29", 1},
        {"2026-04", "2026-04-01", "2026-04-30", 0},
        {"0001-01", "0001-01-01", "0001-01-31", 0},
        {"9999-12", "9999-12-01", "9999-12-31", 0}
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
    {
        assert(filter_month(&f, cases[i].month, cases[i].previous));
        assert(!strcmp(f.start, cases[i].start) && !strcmp(f.end, cases[i].end));
    }
    const char *invalid[] = {"", "0000-01", "2026-00", "2026-13", "2026-1", "2026/01",
                             "202a-01", "2026-0x", " 026-01", "2026-01 ", "2026-01-01"};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++)
        assert(!filter_month(&f, invalid[i], 0));
    assert(!filter_month(&f, "0001-01", 1));
}

int main(void) {
 test_month();
 Record r = {0};
 const char *valid[] = {"张三", "Alice123", " 小王_2 ", "Mary-Jane", "!", "　张三　"};
 const char *invalid[] = {"", "   ", "　", " \xc2\xa0　", "a\nb", "a\rb", "a\tb", "a\x1b", "a\x7f", "a\xc2\x85", "a\xe2\x80\xa8", "a\xe2\x80\xa9", "\xc0\xaf", "\xed\xa0\x80", "\xe4\xb8"};
 strcpy(r.date, "2026-12-07"); strcpy(r.category, "food"); r.cents = 1;
 for (size_t i = 0; i < sizeof valid / sizeof valid[0]; ++i) {
  strcpy(r.member, valid[i]); assert(record_valid(&r)); assert(!strcmp(r.member, valid[i]));
 }
 for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
  strcpy(r.member, invalid[i]); assert(!record_valid(&r));
 }
 memset(r.member, 'a', sizeof r.member); assert(!record_valid(&r));
 r.member[sizeof r.member - 1] = 0; assert(record_valid(&r));
 int64_t n; char s[64];
 assert(date_valid("2000-02-29")); assert(!date_valid("1900-02-29")); assert(!date_valid("2026-04-31")); assert(!date_valid("0000-01-01"));
 assert(money_parse("92233720368547758.07",&n)&&n==INT64_MAX);
 assert(!money_parse("92233720368547758.08",&n)); assert(!money_parse("1.001",&n)); assert(!money_parse("0",&n)); assert(!money_parse("-1",&n)); assert(!money_parse("1e2",&n));
 assert(money_parse("12.3",&n)&&n==1230); money_format(n,s,sizeof s); assert(!strcmp(s,"12.30")); return 0;
}
