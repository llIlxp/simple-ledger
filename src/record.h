#ifndef RECORD_H //Include Guard
#define RECORD_H
#include <stdint.h>
#include <stddef.h>

typedef struct
{
    int64_t id;
    char date[11], member[129], category[129], note[1025];
    int type;
    int64_t cents;/* Stored as cents to avoid floating-point precision issues. */
} Record;

/* Empty strings mean no restriction.
 * Dates are inclusive bounds in YYYY-MM-DD format.
 * type: -1 = all, 0 = expense, 1 = income.
 */
typedef struct
{
    char start[11], end[11], member[129], category[129], keyword[1025];
    int type;///* After zero-initialization, set type to -1 to include both record types. */
} Filter;

int date_valid(const char *s);//e.g.2026-12-07

/* Parses a string representing a monetary amount into cents.
 * Returns 1 on success, 0 on failure. The output is stored in *out.
 * The input string can be in the format "123.45" or "123", and it must represent a positive amount.
 */
int money_parse(const char *s, int64_t *out);
void money_format(int64_t cents, char *out, size_t size);

/* Trims leading/trailing ASCII spaces in place; input() applies it to every CLI line. */
void trim_spaces(char *name, size_t capacity);
int record_valid(const Record *r);
int filter_valid(const Filter *f);
#endif
