#ifndef REPORT_H
#define REPORT_H
#include "database.h"

typedef struct
{
    char key[129];
    int64_t income, expense;
    int percent_tenths; /* Category mode only. */
} ReportGroup;

typedef struct
{
    ReportGroup *rows;
    size_t count;
    int64_t category_total;
} Report;

/* Modes: 0 totals, 1 expense categories, 2 months, 3 members.
 * Pass an unused output. On failure it is empty and db->error describes why.
 * Release successful results with report_free. */
int report_collect(Database *db, const Filter *filter, int mode, Report *out);
void report_free(Report *report);
int report_show(Database *db, const Filter *filter, int mode);
#endif
