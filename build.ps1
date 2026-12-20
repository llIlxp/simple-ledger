$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force build | Out-Null
$flags = @('-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-Isrc', '-Ivendor')
& gcc @flags -Wno-unused-parameter -Wno-unused-but-set-variable -c vendor/sqlite3.c -o build/sqlite3.o
if ($LASTEXITCODE) { throw 'SQLite compilation failed' }
& gcc @flags src/main.c src/cli.c src/database.c src/record.c src/report.c src/export.c build/sqlite3.o -o ledger.exe
if ($LASTEXITCODE) { throw 'Application compilation failed' }
& gcc @flags tests/test_record.c src/record.c -o build/test_record.exe
if ($LASTEXITCODE) { throw 'Record test compilation failed' }
& ./build/test_record.exe
if ($LASTEXITCODE) { throw 'Record tests failed' }
& gcc @flags tests/test_database.c src/database.c src/record.c build/sqlite3.o -o build/test_database.exe
if ($LASTEXITCODE) { throw 'Database test compilation failed' }
& ./build/test_database.exe
if ($LASTEXITCODE) { throw 'Database tests failed' }
& gcc @flags tests/test_export.c src/export.c src/database.c src/record.c build/sqlite3.o -o build/test_export.exe
if ($LASTEXITCODE) { throw 'Export test compilation failed' }
& ./build/test_export.exe
if ($LASTEXITCODE) { throw 'Export tests failed' }
& gcc @flags tests/test_report.c src/report.c src/database.c src/record.c build/sqlite3.o -o build/test_report.exe
if ($LASTEXITCODE) { throw 'Report test compilation failed' }
& ./build/test_report.exe
if ($LASTEXITCODE) { throw 'Report tests failed' }
