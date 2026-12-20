#include "export.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif

typedef struct
{
    FILE *fp;
    int ok;
} ExportCtx;

/* RFC 4180 quoting: wrap when the field holds comma, quote, CR or LF; double quotes. */
static int write_field(FILE *fp, const char *s)
{
    const char *p;
    int quote = 0;
    for (p = s; *p; p++)
        if (*p == ',' || *p == '"' || *p == '\r' || *p == '\n')
        {
            quote = 1;
            break;
        }
    if (!quote)
        return fputs(s, fp) != EOF;
    if (fputc('"', fp) == EOF)
        return 0;
    for (p = s; *p; p++)
    {
        if (*p == '"' && fputc('"', fp) == EOF)
            return 0;
        if (fputc((unsigned char)*p, fp) == EOF)
            return 0;
    }
    return fputc('"', fp) != EOF;
}

static int write_row(const Record *r, void *context)
{
    ExportCtx *ctx = context;
    char amount[64];
    money_format(r->cents, amount, sizeof amount);
    if (fprintf(ctx->fp, "%" PRId64 ",", r->id) < 0 ||
        !write_field(ctx->fp, r->date) || fputc(',', ctx->fp) == EOF ||
        !write_field(ctx->fp, r->member) || fputc(',', ctx->fp) == EOF ||
        fprintf(ctx->fp, "%d,", r->type) < 0 ||
        !write_field(ctx->fp, r->category) || fputc(',', ctx->fp) == EOF ||
        !write_field(ctx->fp, amount) || fputc(',', ctx->fp) == EOF ||
        !write_field(ctx->fp, r->note) || fputc('\n', ctx->fp) == EOF)
    {
        ctx->ok = 0;
        return 0; /* Stop db_list; caller reports the real cause. */
    }
    return 1;
}

int export_csv(Database *db, const Filter *filter, const char *path, char *error, size_t error_size)
{
    char tmp[260], detail[256];
    ExportCtx ctx;
    FILE *fp;
    int header_ok, list_ok, close_ok, ok = 1;

    if (error && error_size)
        error[0] = 0;
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp)
    {
        if (error && error_size)
            snprintf(error, error_size, "导出失败：文件名过长");
        return 0;
    }
    fp = fopen(tmp, "wbx");
    if (!fp)
    {
        if (error && error_size)
        {
            if (errno == EEXIST)
                snprintf(error, error_size, "导出失败：临时文件已存在，请更换导出文件名。");
            else
                snprintf(error, error_size, "导出失败：无法创建临时文件 %s", tmp);
        }
        return 0;
    }
    /* UTF-8 BOM makes the file open correctly in Excel on Windows. */
    header_ok = fwrite("\xEF\xBB\xBF", 1, 3, fp) == 3 &&
                fputs("id,date,member,type,category,amount,note\n", fp) != EOF;
    list_ok = 0;
    ctx.fp = fp;
    ctx.ok = 1;
    if (header_ok)
        list_ok = db_list(db, filter, write_row, &ctx);
    if (!header_ok || !list_ok || !ctx.ok)
        ok = 0;

    close_ok = fclose(fp) == 0;
    if (!close_ok)
        ok = 0;
    if (!ok)
    {
        remove(tmp); /* Never leave a partial file that looks complete. */
        if (error && error_size)
        {
            /* Snapshot db->error first: the caller may pass db->error itself as
             * the output buffer, so formatting from it directly would overlap. */
            snprintf(detail, sizeof detail, "%s", db->error);
            if (!header_ok || !ctx.ok || !close_ok)
                snprintf(error, error_size, "导出失败：写入文件时发生错误");
            else
                snprintf(error, error_size, "导出失败：%s", detail);
        }
        return 0;
    }
#ifdef _WIN32
    /* Replace atomically: the old destination stays intact until the new one
     * is ready, and MOVEFILE_WRITE_THROUGH flushes before returning. */
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
#else
    if (rename(tmp, path) != 0)
#endif
    {
        remove(tmp);
        if (error && error_size)
            snprintf(error, error_size, "导出失败：无法写入目标文件 %s", path);
        return 0;
    }
    return 1;
}
