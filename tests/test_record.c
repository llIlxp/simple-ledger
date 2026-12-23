#include "record.h"
#include <assert.h>
#include <string.h>
int main(void) {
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
 strcpy(r.member, "  a b  "); trim_spaces(r.member, sizeof r.member); assert(!strcmp(r.member, "a b"));
 strcpy(r.member, "　x　"); trim_spaces(r.member, sizeof r.member); assert(!strcmp(r.member, "　x　"));
 strcpy(r.member, "   "); trim_spaces(r.member, sizeof r.member); assert(!r.member[0]);
 int64_t n; char s[64];
 assert(date_valid("2000-02-29")); assert(!date_valid("1900-02-29")); assert(!date_valid("2026-04-31")); assert(!date_valid("0000-01-01"));
 assert(money_parse("92233720368547758.07",&n)&&n==INT64_MAX);
 assert(!money_parse("92233720368547758.08",&n)); assert(!money_parse("1.001",&n)); assert(!money_parse("0",&n)); assert(!money_parse("-1",&n)); assert(!money_parse("1e2",&n));
 assert(money_parse("12.3",&n)&&n==1230); money_format(n,s,sizeof s); assert(!strcmp(s,"12.30")); return 0;
}
