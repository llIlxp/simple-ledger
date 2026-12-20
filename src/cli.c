#include "cli.h"
#include "export.h"
#include "report.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <errno.h>
#include <stdlib.h>
#include <time.h>
static int input(const char *prompt, char *out, size_t size)
{
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(out, (int)size, stdin))
        return 0;
    char *newline = strchr(out, '\n');
    if (newline)
        *newline = 0;
    else
    {
        int c = getchar();
        if (c != '\n' && c != EOF)
        { /* Drain the entire rejected line so its tail cannot become the next answer. */
            while ((c = getchar()) != '\n' && c != EOF)
            {
            }
            puts("输入过长，本次操作取消。");
            return 0;
        }
    }
    size_t len = strlen(out);
    if (len && out[len - 1] == '\r')
        out[len - 1] = 0;
    return 1;
}
static int show(const Record *r, void *unused)
{
    char amount[64];
    (void)unused;
    money_format(r->cents, amount, sizeof amount);
    printf("编号 %" PRId64 " | %s | %s | %s | %s | %s | %s\n", r->id, r->date, r->member, r->type ? "收入" : "支出", r->category, amount, r->note);
    return 1;
}
static int read_record(Record *r)
{
    char type[8], amount[64];
    if (!input("日期 YYYY-MM-DD：", r->date, sizeof r->date) || !input("成员姓名：", r->member, sizeof r->member) || !input("类型（0 支出，1 收入）：", type, sizeof type) || !input("分类：", r->category, sizeof r->category) || !input("金额（最多两位小数）：", amount, sizeof amount) || !input("备注（可空）：", r->note, sizeof r->note))
        return 0;
    r->type = !strcmp(type, "0") ? 0 : !strcmp(type, "1") ? 1
                                                          : -1;
    if (!money_parse(amount, &r->cents) || !record_valid(r))
    {
        puts("记录无效，请检查日期、必填字段、类型和金额。");
        return 0;
    }
    return 1;
}
static int read_range(Filter *f)
{
    return input("开始日期（含当天，留空不限）：", f->start, sizeof f->start) &&
           input("结束日期（含当天，留空不限）：", f->end, sizeof f->end);
}

static int read_query_dates(Filter *f)
{
    char choice[16], month[16];
    if (!input("日期筛选（1 不限日期，2 本月，3 上月，4 指定月份，5 自定义起止日期）：", choice, sizeof choice))
        return 0;
    if (!strcmp(choice, "1"))
        return 1;
    if (!strcmp(choice, "5"))
        return read_range(f);
    if (!strcmp(choice, "4"))
    {
        if (!input("月份 YYYY-MM：", month, sizeof month))
            return 0;
        if (filter_month(f, month, 0))
            return 1;
        puts("月份无效，请按 YYYY-MM 格式输入有效年月。");
        return 0;
    }
    if (!strcmp(choice, "2") || !strcmp(choice, "3"))
    {
        time_t now = time(NULL);
        struct tm *local = now == (time_t)-1 ? NULL : localtime(&now);
        if (local && strftime(month, sizeof month, "%Y-%m", local) &&
            filter_month(f, month, choice[0] == '3'))
            return 1;
        puts("无法确定本地月份。");
        return 0;
    }
    puts("选项无效。");
    return 0;
}

static int read_filter(Filter *f, int full)
{
    memset(f, 0, sizeof *f);
    f->type = -1;
    if (!(full ? read_query_dates(f) : read_range(f)))
        return 0;
    if (full)
    {
        char type[8];
        if (!input("成员（留空不限）：", f->member, sizeof f->member) || !input("类型（0 支出，1 收入，留空不限）：", type, sizeof type) || !input("分类（留空不限）：", f->category, sizeof f->category) || !input("备注关键词（留空不限）：", f->keyword, sizeof f->keyword))
            return 0;
        f->type = !type[0] ? -1 : !strcmp(type, "0") ? 0
                              : !strcmp(type, "1")   ? 1
                                                     : 2;
    }
    if (!filter_valid(f))
    {
        puts("筛选日期或类型无效。");
        return 0;
    }
    return 1;
}
static int read_id(int64_t *id)
{
    char text[32], *end;
    if (!input("记录编号：", text, sizeof text))
        return 0;
    for (size_t i = 0; text[i]; i++)
        if (text[i] < '0' || text[i] > '9')
        {
            puts("编号无效。");
            return 0;
        }
    errno = 0;
    int64_t n = strtoll(text, &end, 10);
    if (errno || end == text || *end || n <= 0)
    {
        puts("编号无效。");
        return 0;
    }
    *id = n;
    return 1;
}
void cli_run(Database *db)
{
    char choice[16];
    while (!feof(stdin))
    {
        puts("\n1 记一笔  2 查看全部  3 组合筛选  4 修改  5 删除\n6 总收支  7 分类支出  8 每月收支  9 成员收支  E 导出CSV  0 退出");
        if (!input("请选择：", choice, sizeof choice))
            continue;
        if (!strcmp(choice, "0"))
            break;
        if (!strcmp(choice, "E") || !strcmp(choice, "e"))
        {
            char path[260], answer[16], err[256];
            Filter ef = {0};
            ef.type = -1;
            if (!input("导出文件名（自动补全 .csv，默认 data/records.csv）：", path, sizeof path))
                continue;
            if (!path[0])
                strcpy(path, "data/records.csv");
            size_t len = strlen(path);
            int append_csv = len < 4 || _stricmp(path + len - 4, ".csv") != 0;
            /* Reserve space for the temporary suffix and the terminating NUL. */
            if (len + (append_csv ? 4 : 0) + sizeof ".tmp" > sizeof path)
            {
                puts("导出失败：文件名过长");
                continue;
            }
            if (append_csv)
                strcpy(path + len, ".csv");
            if (!read_filter(&ef, 0))
                continue;
            printf("将导出到 %s，覆盖同名文件。确认？输入 y 继续：", path);
            if (!input("", answer, sizeof answer) || strcmp(answer, "y"))
            {
                puts("已取消。");
                continue;
            }
            if (export_csv(db, &ef, path, err, sizeof err))
                puts("已导出。");
            else
                puts(err);
            continue;
        }
        if (strlen(choice) != 1 || choice[0] < '1' || choice[0] > '9')
        {
            puts("选项无效。");
            continue;
        }
        int action = choice[0] - '0', ok = 1;
        Filter f = {0};
        f.type = -1;
        Record r = {0};
        if (action == 1)
        {
            if (!read_record(&r))
                continue;
            ok = db_save(db, &r, 0);
            if (ok)
                puts("已添加。");
        }
        else if (action == 2)
            ok = db_list(db, &f, show, NULL);
        else if (action == 3)
        {
            if (!read_filter(&f, 1))
                continue;
            ok = db_list(db, &f, show, NULL);
        }
        else if (action == 4 || action == 5)
        {
            if (!read_id(&r.id))
                continue;
            if (!db_get(db, r.id, &r))
            {
                puts(db->error);
                continue;
            }
            show(&r, NULL);
            if (action == 4)
            {
                puts("请重新输入全部字段：");
                if (!read_record(&r))
                    continue;
                ok = db_save(db, &r, 1);
                if (ok)
                    puts("已修改。");
            }
            else
            {
                char answer[16];
                if (!input("确认删除？输入 y 确认，其他输入取消：", answer, sizeof answer) || strcmp(answer, "y"))
                {
                    puts("已取消。");
                    continue;
                }
                ok = db_delete(db, r.id);
                if (ok)
                    puts("已删除。");
            }
        }
        else
        {
            if (!read_filter(&f, 0))
                continue;
            ok = report_show(db, &f, action - 6);
        }
        if (!ok)
            puts(db->error);
    }
}
