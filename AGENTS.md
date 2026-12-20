# Simple Ledger Agent Context

## Project

Build a Windows command-line multi-member ledger in C11 with SQLite3. Members
are represented only by `member_name` on each record. There are no accounts,
authentication, synchronization, or financial settlement features.

The repository is currently in its initial documentation stage. Inspect the
workspace before making changes and continue incrementally within the scope
below.

## Required Functionality

- Add income and expense records.
- List all records by date descending, then ID descending.
- Filter by inclusive date range, member, record type, category, and literal note keyword. A month is represented by its first and last dates.
- Edit records.
- Delete records only after confirmation.
- Report monthly income, expenses, and balance; income and expenses by member;
  and expenses by category.
- CSV export is deferred beyond the first release.
- Move confirmed deletions to a recycle bin and allow restoration by ID.
  Exclude deleted records from normal queries, edits, reports, and CSV exports.
- Persist data in `data/ledger.db`.

## Out of Scope

Do not add reimbursement, debt tracking, expense splitting, users, passwords,
permissions, synchronization, GUI, budget alerts, complex accounts, networking,
or cloud services.

## Technical Constraints

- Language: C11.
- Platform: Windows 10/11.
- Compiler: MinGW-w64 GCC.
- Use PowerShell for host commands.
- Use Chinese for user-facing CLI prompts, menus, results, and errors.
- Use English for source identifiers, comments, project documentation, and
  commit messages.
- Treat source files and record text as UTF-8.
- Include `sqlite3.c` and `sqlite3.h` in the repository.
- Use prepared statements for all SQL containing values.
- Use transactions for inserts, updates, and deletes.
- Store money as `int64_t` cents. Never use floating-point types for money.
- Store dates as `YYYY-MM-DD`.
- Support UTF-8 text, including Chinese, in names, categories, and notes.

## Database

```sql
CREATE TABLE records (
    id           INTEGER PRIMARY KEY,
    date         TEXT    NOT NULL,
    member_name  TEXT    NOT NULL,
    record_type  INTEGER NOT NULL CHECK(record_type IN (0, 1)),
    category     TEXT    NOT NULL,
    amount_cents INTEGER NOT NULL CHECK(amount_cents > 0),
    note         TEXT,
    is_deleted   INTEGER NOT NULL DEFAULT 0 CHECK(is_deleted IN (0, 1))
);
```

- `record_type = 0`: expense.
- `record_type = 1`: income.
- Monthly balance: income minus expenses.
- Create `data/` and the table on first launch.
- Never commit database files or backups.

## Architecture

Target modules under `src/`:

- `database`: SQLite lifecycle, schema, CRUD, filters, transactions, soft deletion and restoration.
- `record`: record model, money conversion, shared validation.
- `report`: monthly, member, and category aggregation.
- `export`: CSV generation and file output.
- `cli`: menus, input handling, confirmations, and display.
- `main`: initialization, top-level flow, cleanup.

Keep database behavior behind the database API. Return explicit status/error
information; never report success when a database operation fails.

## Validation

- Reject empty or invalid calendar dates, including invalid leap days.
- Reject zero, negative, non-numeric, and overflowing amounts.
- Reject or safely truncate oversized input without crashing.
- Reject amounts with more than two decimal places; never round silently.
- Roll back failed mutations and preserve existing data.
- Close SQLite statements and database handles on every exit path.

## Build and Verification

Use these warning flags:

```text
-std=c11 -Wall -Wextra -Wpedantic
```

Expected build output: `ledger.exe`. A `Makefile` is required. Verify each
completed module before moving on. Relevant acceptance checks include:

- Persistence across program restarts.
- Correct CRUD and filtering behavior.
- Correct reports and monthly balance.
- Deletion defaults to cancellation and requires explicit confirmation.
- Safe handling of invalid and oversized input.
- Usable queries with 10,000 records.
- Warning-free compilation.

Use `data/ledger.db` for normal execution and a temporary database for tests.
Do not commit generated executables, local databases, backups, or build output
unless explicitly requested.

