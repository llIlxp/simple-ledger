#include "record.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
static int month_days(int y, int m)
{
    static const int days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return days[m] + (m == 2 && y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}

/* Callers check the full input length before parsing the YYYY-MM prefix. */
static int parse_month_prefix(const char *s, int *year, int *month)
{
    if (s[4] != '-')
        return 0;
    for (int i = 0; i < 7; i++)
        if (i != 4 && (s[i] < '0' || s[i] > '9'))
            return 0;
    *year = 0;
    for (int i = 0; i < 4; i++)
        *year = *year * 10 + s[i] - '0';
    *month = (s[5] - '0') * 10 + s[6] - '0';
    return *year > 0 && *month >= 1 && *month <= 12;
}

int filter_month(Filter *f, const char *month, int previous)
{
    int y, m;
    if (strlen(month) != 7 || !parse_month_prefix(month, &y, &m))
        return 0;
    if (previous)
    {
        m--;
        if (!m)
        {
            m = 12;
            y--;
        }
    }
    if (y < 1 || y > 9999 || m < 1 || m > 12)
        return 0;
    int last = month_days(y, m);
    if (last < 28 || last > 31)
        return 0;
    snprintf(f->start, sizeof f->start, "%04d-%02d-01", y, m);
    snprintf(f->end, sizeof f->end, "%04d-%02d-%02d", y, m, last);
    return 1;
}

int date_valid(const char *s)
{
    int y, m;
    if (strlen(s) != 10 || !parse_month_prefix(s, &y, &m) || s[7] != '-' ||
        s[8] < '0' || s[8] > '9' || s[9] < '0' || s[9] > '9')
        return 0;
    int d = (s[8] - '0') * 10 + s[9] - '0';
    return d >= 1 && d <= month_days(y, m);
}
int money_parse(const char *s, int64_t *out)
{
    int64_t n = 0;
    int digits = 0, fractional = -1;
    /* Accumulate cents directly; checking before multiplication avoids signed overflow. */
    for (; *s; s++)
    {
        if (*s == '.' && fractional < 0 && digits)
        {
            fractional = 0;
            continue;
        }
        if (*s < '0' || *s > '9' || fractional == 2)
            return 0;
        if (n > (INT64_MAX - (*s - '0')) / 10)
            return 0;
        n = n * 10 + *s - '0';
        digits++;
        if (fractional >= 0)
            fractional++;
    }
    if (!digits || fractional == 0)
        return 0;
    int padding = fractional < 0 ? 2 : 2 - fractional;
    while (padding--)
    {
        if (n > INT64_MAX / 10)
            return 0;
        n *= 10;
    }
    if (n == 0)
        return 0;
    *out = n;
    return 1;
}

void money_format(int64_t cents, char *out, size_t size)
{
    uint64_t n = cents < 0 ? (uint64_t)(-(cents + 1)) + 1 : (uint64_t)cents; // it is actually ABS(),it is a trick to avoid signed overflow when cents==INT64_MIN
    snprintf(out, size, "%s%" PRIu64 ".%02" PRIu64, cents < 0 ? "-" : "", n / 100, n % 100);
}

/* Decode bounded UTF-8 independently of the Windows locale. Preserve spaces. */
static int member_valid(const char *name, size_t capacity)
{
    size_t i = 0;
    int has_text = 0;
    while (i < capacity && name[i])
    {
        unsigned char lead = (unsigned char)name[i++];
        uint32_t cp = lead, minimum = 0;
        unsigned int remaining = 0;
        if (lead >= 0xc2 && lead <= 0xdf)
            cp = lead & 0x1f, remaining = 1, minimum = 0x80;
        else if (lead >= 0xe0 && lead <= 0xef)
            cp = lead & 0x0f, remaining = 2, minimum = 0x800;
        else if (lead >= 0xf0 && lead <= 0xf4)
            cp = lead & 7, remaining = 3, minimum = 0x10000;
        else if (lead >= 0x80)
            return 0;
        while (remaining--)
        {
            if (i >= capacity || ((unsigned char)name[i] & 0xc0) != 0x80)
                return 0;
            cp = (cp << 6) | ((unsigned char)name[i++] & 0x3f);
        }
        if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
            return 0;
        /* C0/C1 controls and Unicode line/paragraph separators are forbidden. */
        if (cp < 0x20 || (cp >= 0x7f && cp <= 0x9f) || cp == 0x2028 || cp == 0x2029)
            return 0;
        if (!(cp == 0x20 || cp == 0xa0 || cp == 0x1680 ||
              (cp >= 0x2000 && cp <= 0x200a) || cp == 0x202f ||
              cp == 0x205f || cp == 0x3000))
            has_text = 1;
    }
    return i < capacity && has_text;
}

int record_valid(const Record *r) { return date_valid(r->date) && member_valid(r->member, sizeof r->member) && r->category[0] && (r->type == 0 || r->type == 1) && r->cents > 0; }
int filter_valid(const Filter *f) { return (!f->start[0] || date_valid(f->start)) && (!f->end[0] || date_valid(f->end)) && (!f->start[0] || !f->end[0] || strcmp(f->start, f->end) <= 0) && f->type >= -1 && f->type <= 1; }
