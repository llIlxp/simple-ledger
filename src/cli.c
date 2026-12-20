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
static int read_note(Record *r, const Record *current)
{
    if (!current)
        return input("备注（可空）：", r->note, sizeof r->note);

    char action[8];
    printf("备注［%s］", current->note);
    if (!input("（回车保留，1 改写，2 清空）：", action, sizeof action))
        return 0;
    if (!action[0])
        return 1;
    if (!strcmp(action, "2"))
    {
        r->note[0] = 0;
        return 1;
    }
    if (strcmp(action, "1"))
    {
        puts("备注操作无效，本次操作取消。");
        return 0;
    }
    if (!input("新备注（回车保留原值）：", r->note, sizeof r->note))
        return 0;
    if (!r->note[0])
        strcpy(r->note, current->note);
    return 1;
}

static int read_field(const char *label, char *out, size_t size, const char *fallback)
{
    printf("%s", label);
    if (fallback)
        printf("［%s］", fallback);
    if (!input("：", out, size))
        return 0;
    if (!out[0] && fallback)
        snprintf(out, size, "%s", fallback);
    return 1;
}

static int read_record(Record *r, const Record *current)
{
    char type[8], amount[64], old_type[8], old_amount[64], today[11];
    if (current)
    {
        *r = *current;
        snprintf(old_type, sizeof old_type, "%d", current->type);
        money_format(current->cents, old_amount, sizeof old_amount);
        puts("直接回车保留各字段原值。");
    }
    else
    {
        time_t now = time(NULL);
        struct tm *local = now == (time_t)-1 ? NULL : localtime(&now);
        if (!local || !strftime(today, sizeof today, "%Y-%m-%d", local))
        {
            puts("无法获取本地日期，本次操作取消。");
            return 0;
        }
    }
    if (!read_field(current ? "日期 YYYY-MM-DD" : "日期 YYYY-MM-DD（回车使用今天）",
                    r->date, sizeof r->date, current ? current->date : today) ||
        !read_field("成员姓名", r->member, sizeof r->member, current ? current->member : NULL) ||
        !read_field("类型（0 支出，1 收入）", type, sizeof type, current ? old_type : NULL) ||
        !read_field("分类", r->category, sizeof r->category, current ? current->category : NULL) ||
        !read_field("金额（最多两位小数）", amount, sizeof amount, current ? old_amount : NULL) ||
        !read_note(r, current))
        return 0;
    r->type = !strcmp(type, "0") ? 0 : !strcmp(type, "1") ? 1 : -1;
    if (!money_parse(amount, &r->cents) || !record_valid(r))
    {
        puts("记录无效，请检查日期、必填字段、类型和金额。");
        return 0;
    }
    return 1;
}
static int read_filter(Filter *f, int full)
{
    memset(f, 0, sizeof *f);
    f->type = -1;
    if (!input("开始日期（含当天，留空不限）：", f->start, sizeof f->start) || !input("结束日期（含当天，留空不限）：", f->end, sizeof f->end))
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
            if (!read_record(&r, NULL))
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
                Record edited;
                if (!read_record(&edited, &r))
                    continue;
                ok = db_save(db, &edited, 1);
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
