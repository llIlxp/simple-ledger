# Simple Ledger

A local Windows C11 ledger with Chinese UTF-8 menus and SQLite persistence.

## Build and run

From the repository root in PowerShell, with MinGW-w64 GCC on PATH:

```powershell
./build.ps1
./ledger.exe
```

Alternatively, run `mingw32-make` and `mingw32-make test` if GNU Make is installed.
The PowerShell build script compiles the application and runs unit/integration tests.
SQLite 3.53.4 amalgamation is vendored from https://www.sqlite.org/2026/sqlite-amalgamation-3530400.zip.
Third-party unused-parameter and unused-but-set-variable warnings are disabled only
for SQLite. All application files use `-std=c11 -Wall -Wextra -Wpedantic`.

## First release

Add, list, combine filters, replace records by ID, and delete with explicit `y`
confirmation. Filters include inclusive date bounds, exact member/category/type,
and literal note substring. Records sort by date descending, then ID descending.
Reports include totals, category expenses descending, monthly totals and member totals.
Reports accept date ranges. Use the first and last calendar dates for a month filter.
CSV export is available from the main menu (`E`); backups are deferred.

Money accepts digits with an optional decimal point and one or two fractional digits.
No rounding, signs, exponent notation or zero amounts are accepted. Dates use years
0001 through 9999. Names and categories allow 128 UTF-8 bytes; notes allow 1024 bytes.
Oversized lines cancel the operation and are drained before the next prompt.
EOF cancels unfinished input and exits. Editing replaces all fields; deletion defaults
to cancellation. Input must be UTF-8; use a UTF-8 capable Windows terminal/font.

## Category expenses

Choose 7 and leave either inclusive date bound blank for an open range.
Expenses sort by descending cents, then ascending UTF-8 category bytes.
Shares round half up to one decimal place independently, so their sum can
differ from 100%. Positive shares rounding to zero display as <0.1%.
Each # represents five percentage points, rounded half up from the original
ratio (shares below 2.5% have an empty bar). Names follow the fixed columns
so long labels can wrap without shifting the numbers. An overflowing total
cancels the entire report.

## CSV export

Choose `E` in the main menu, enter a destination (default `data/records.csv`),
optionally restrict the date range, then type `y` to confirm overwrite.
The CLI appends `.csv` before confirmation unless the name already ends in
`.csv` (case-insensitive). For example, `report.txt` becomes `report.txt.csv`
and `report.CSV` stays unchanged. The file
is UTF-8 with a BOM so Excel opens Chinese text correctly. Columns:
`id,date,member,type,category,amount,note`, where `type` is 0 for expense and 1
for income and `amount` is in yuan with two decimals. Fields containing a comma,
double quote, CR or LF are quoted and internal quotes are doubled (RFC 4180).
Export writes to a temporary file with the suffix `.tmp` and replaces the
destination only after a successful write and close. If the temporary file
already exists, export stops without changing either file. Choose another
destination name to try again.

## Reading the code

Start with `src/main.c`, then `cli.c`: input -> validation -> database API -> display.
`record.c` owns calendar and integer-money rules. `database.c` owns SQL, bindings,
statement lifetime and transactions. `report.c` aggregates records returned by the
API and detects integer overflow before displaying any partial report.

Review pre-multiplication overflow checks, bound SQL values, rollback paths, and
input draining. Tests use `build/test.db`; normal use creates `data/ledger.db`
relative to the working directory. Run from the repository root consistently.

## Verification and limits

Tests cover leap days, money bounds, CRUD, reopen persistence, combined filters,
Chinese text, SQL-like member text, rollback after a failing trigger, 10,000 rows
and CSV quoting/bounds/overwrite.
Manual checks: add income 100.50 and expense 20.25, restart and list, then verify
balance 80.25. Try editing an ID, cancelling deletion, confirming deletion, invalid
dates, overly long names and inclusive date filters.

Reports are computed in memory; grouping uses linear lookup and is intended for a
small household, not many thousands of unique members/categories. Aggregate overflow
returns an error. Direct external database edits are unsupported. No concurrent
editing workflow, backup, authentication or synchronization is included.
CSV export correctness is covered by `tests/test_export.c`.
Generated binaries, build directories and databases are ignored by Git.
