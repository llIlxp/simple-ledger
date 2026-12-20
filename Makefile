CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -Isrc -Ivendor
SOURCES = src/main.c src/cli.c src/database.c src/record.c src/report.c src/export.c

all: ledger.exe

build:
	powershell -NoProfile -Command "New-Item -ItemType Directory -Force build | Out-Null"

build/sqlite3.o: vendor/sqlite3.c vendor/sqlite3.h | build
	$(CC) $(CFLAGS) -Wno-unused-parameter -Wno-unused-but-set-variable -c vendor/sqlite3.c -o $@

ledger.exe: $(SOURCES) src/cli.h src/database.h src/record.h src/report.h src/export.h build/sqlite3.o
	$(CC) $(CFLAGS) $(SOURCES) build/sqlite3.o -o $@

test: build/sqlite3.o
	$(CC) $(CFLAGS) tests/test_record.c src/record.c -o build/test_record.exe
	./build/test_record.exe
	$(CC) $(CFLAGS) tests/test_database.c src/database.c src/record.c build/sqlite3.o -o build/test_database.exe
	./build/test_database.exe
	$(CC) $(CFLAGS) tests/test_export.c src/export.c src/database.c src/record.c build/sqlite3.o -o build/test_export.exe
	./build/test_export.exe
	$(CC) $(CFLAGS) tests/test_report.c src/report.c src/database.c src/record.c build/sqlite3.o -o build/test_report.exe
	./build/test_report.exe
