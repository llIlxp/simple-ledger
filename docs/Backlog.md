# Simple Ledger backlog

17 items. IDs stay fixed when priorities change. Count #3 and #4 as one review.

## Current queue

| IDs | Work | Status | Branch | Worktree |
| --- | --- | --- | --- | --- |
| #1 | Recycle bin | Awaiting human review | `llIlxp-patch-1` | `D:\Projects\SimpleLedger\main` |
| #3, #4 | Record input | Awaiting human review | `codex/smart-input` | `D:\Projects\SimpleLedger\worktrees\smart-input` |
| #2 | Month shortcuts | Awaiting human review | `codex/month-filter` | `D:\Projects\SimpleLedger\worktrees\month-filter` |
| #7 | Expense chart | Awaiting human review | `codex/category-chart` | `D:\Projects\SimpleLedger\worktrees\category-chart` |

Review commits: #3/#4 `a6da0d7`, #2 `a16b75f`, #7 `be6b8fa`.
The three new branches start at main (`056f9ce`). They do not include #1 or this file.
Each developer reported passing tests and a warning-free build. For #7, verify the Makefile build and terminal font compatibility during review.

### #1 Recycle bin

Require explicit confirmation and default to cancellation. Keep deleted records
in the database and restore them by ID. Review migration of existing databases,
rollback on failure, persistence after restart, and exclusion from normal lists,
edits, reports and CSV exports. Check that restoration preserves all fields.

### #3 and #4 Record input

- #3 Show current values while editing. Enter keeps each field unchanged,
  including the date. Provide an explicit way to clear a note.
- #4 On creation only, Enter at the date prompt uses today's local date.
  Keep other required fields mandatory. Leave blank filter dates unrestricted.
- Check that editing only the amount preserves an old date and a Chinese note.
  Reject invalid explicit dates and amounts without changing the stored record.

### #2 Month shortcuts

Offer this month, last month and a specific YYYY-MM in the record query.
Convert the selection to inclusive first and last dates. Keep manual ranges
and the existing member, type, category and note filters available.
Test January rollover, leap February, both endpoints and adjacent dates.

### #7 Expense chart

Show category totals, percentages of total expenses and proportional text bars
for the selected period. Exclude income. Keep calculations separate from CLI
output for reuse in #14. Keep money in integer cents and avoid overflow when
scaling. Test zero expenses, one category, unequal shares and Chinese labels.

## Next available slots

Start one item when capacity opens. The suggested order below is flexible.

| ID | Status | Scope | Review focus |
| --- | --- | --- | --- |
| #17 | Ready to plan | Replace empty tables with guidance. Offer add for an empty ledger, clear filters for no matches, and import once #5 exists. | Keep query errors distinct from empty results. |
| #10 | Ready to plan | Show minimum, maximum and mean expense for a selected range. Reuse the calculation in #14. | Define rounding to cents, empty results and overflow handling. |

## Follow-up features

Sequencing suggestions reduce overlapping edits. They are not hard dependencies.

| ID | Status | Scope | Suggested timing |
| --- | --- | --- | --- |
| #6 | Idea | Page through records without loading the entire list. Preserve filters and descending date and ID order. | Before #12 |
| #12 | Idea | Search notes, members and categories with one partial text query across all months. Keep the existing note filter. | After #6 |
| #8 | Idea | Compare monthly income, expenses and balance with the previous month. Show changes and handle a zero baseline. | After #2 |
| #9 | Idea | Pick a previously used member or category independently during entry. | After #3 and #4 |
| #11 | Idea | Save named templates combining member, category and note. Prefill these fields for quick date and amount entry. | After #9 |
| #13 | Needs design | Prototype a terminal calendar with daily income and expense totals and day selection for details. | Reuse #2 |
| #14 | Idea | Export a monthly text summary with income, expenses, balance, top three expense categories, largest expense and monthly changes. | Reuse #7, #8 and #10 |

## Design before implementation

| ID | Status | Scope | Decisions to document |
| --- | --- | --- | --- |
| #5 | Needs design | Import income and expense records in bulk from CSV. | File format, duplicates, invalid rows and transaction rollback |
| #15 | Needs design | Create timestamped full database snapshots, list them and restore a selected snapshot. | Consistent snapshots, verification, overwrite confirmation and recovery on failure |
| #16 | Needs design | Browse and filter a history of additions, edits, deletions and restores with timestamps, IDs and before/after values. | Schema migration, retention and atomic writes with each change |

## Review workflow

- Only the project management session updates this file. Keep at most three
  implementations active and pause new starts at five pending human reviews.
- Follow AGENTS.md in each worktree. Build, test with temporary databases,
  self-review and commit locally. Leave the branch available for review.
- Hand off the commit, changed files, key decisions, test results, remaining
  risks and a short manual walkthrough. Do not push or merge without approval.
- Before human review, check integration against current main. Pay particular
  attention to shared CLI changes in #2 and #3/#4 and deleted records once
  #1 lands. Human approval is the final review step. Mark done after merge.
