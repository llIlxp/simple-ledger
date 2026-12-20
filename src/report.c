#include "report.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct
{
    Report *result;
    int mode;
    int overflow;
} Summary;
static int accumulate(const Record *r, void *context)
{
    Summary *state = context;
    Report *s = state->result;
    char month[8];
    const char *key = "合计";
    if (state->mode == 1)
    {
        if (r->type)
            return 1;
        if (r->cents <= 0 || s->category_total > INT64_MAX - r->cents)
        {
            state->overflow = 1;
            return 0;
        }
        s->category_total += r->cents;
        key = r->category;
    }
    if (state->mode == 2)
    {
        memcpy(month, r->date, 7);
        month[7] = 0;
        key = month;
    }
    if (state->mode == 3)
        key = r->member;
    size_t i;
    for (i = 0; i < s->count; i++)
        if (!strcmp(key, s->rows[i].key))
            break;
    if (i == s->count)
    {
        if (s->count >= SIZE_MAX / sizeof *s->rows)
            return 0;
        ReportGroup *p = realloc(s->rows, (s->count + 1) * sizeof *p);
        if (!p)
            return 0;
        s->rows = p;
        memset(&p[i], 0, sizeof p[i]);
        snprintf(p[i].key, sizeof p[i].key, "%s", key);
        s->count++;
    }
    int64_t *total = r->type ? &s->rows[i].income : &s->rows[i].expense;
    if (*total > INT64_MAX - r->cents)
        return 0;
    *total += r->cents;
    return 1;
}
static int by_amount(const void *a, const void *b)
{
    const ReportGroup *x = a, *y = b;
    return x->expense < y->expense ? 1 : x->expense > y->expense ? -1
                                                                 : strcmp(x->key, y->key);
}
static int by_key(const void *a, const void *b) { return strcmp(((const ReportGroup *)a)->key, ((const ReportGroup *)b)->key); }

/* Round part * scale / total half up for 0 < part <= total.
 * Add part modulo total, counting carries. The addition branch stays below
 * total, even when total == INT64_MAX. Only small fixed scales are used. */
static int scaled_share(int64_t part, int64_t total, int scale)
{
    int64_t remainder = total / 2;
    int result = 0;
    for (int i = 0; i < scale; i++)
    {
        if (remainder >= total - part)
        {
            remainder -= total - part;
            result++;
        }
        else
            remainder += part;
    }
    return result;
}

void report_free(Report *report)
{
    free(report->rows);
    *report = (Report){0};
}

int report_collect(Database *db, const Filter *filter, int mode, Report *out)
{
    *out = (Report){0};
    Summary state = {out, mode, 0};
    if (!db_list(db, filter, accumulate, &state))
    {
        if (state.overflow)
            snprintf(db->error, sizeof db->error, "分类支出金额溢出，无法完成统计。");
        report_free(out);
        return 0;
    }
    if (out->count > 1)
        qsort(out->rows, out->count, sizeof *out->rows, mode == 1 ? by_amount : by_key);
    if (mode == 1)
        for (size_t i = 0; i < out->count; i++)
            out->rows[i].percent_tenths = scaled_share(out->rows[i].expense, out->category_total, 1000);
    return 1;
}

static void show_categories(const Report *report, const Filter *filter)
{
    char amount[64];
    money_format(report->category_total, amount, sizeof amount);
    puts("分类支出统计");
    if (!filter->start[0] && !filter->end[0])
        puts("统计期间：全部日期");
    else
        printf("统计期间：%s 至 %s\n", filter->start[0] ? filter->start : "不限",
               filter->end[0] ? filter->end : "不限");
    printf("总支出：%s 元\n", amount);
    if (!report->count)
    {
        puts("统计期间内没有支出记录。");
        return;
    }

    /* Keep variable-width UTF-8 labels after all aligned columns. */
    int width = (int)strlen(amount);
    const char bars[] = "####################";
    for (size_t i = 0; i < report->count; i++)
    {
        const ReportGroup *g = &report->rows[i];
        int pct = g->percent_tenths;
        int length = scaled_share(g->expense, report->category_total, sizeof bars - 1);
        money_format(g->expense, amount, sizeof amount);
        printf("%*s 元  ", width, amount);
        if (pct)
            printf("%3d.%d%%", pct / 10, pct % 10);
        else
            printf(" <0.1%%");
        printf("  %-*.*s  ", (int)sizeof bars - 1, length, bars);
        for (const unsigned char *p = (const unsigned char *)g->key; *p; p++)
            putchar(*p < 32 || *p == 127 ? '?' : *p);
        putchar('\n');
    }
}

int report_show(Database *db, const Filter *filter, int mode)
{
    Report s;
    if (!report_collect(db, filter, mode, &s))
        return 0;
    if (mode == 1)
        show_categories(&s, filter);
    else
    {
        if (!s.count)
            puts("无匹配记录，收入 0.00，支出 0.00，结余 0.00");
        for (size_t i = 0; i < s.count; i++)
        {
            char in[64], out[64], balance[64];
            ReportGroup *g = &s.rows[i];
            money_format(g->income, in, sizeof in);
            money_format(g->expense, out, sizeof out);
            money_format(g->income - g->expense, balance, sizeof balance);
            printf("%s | 收入 %s | 支出 %s | 结余 %s\n", g->key, in, out, balance);
        }
    }
    report_free(&s);
    return 1;
}
