"""Run the built CLI against an isolated ledger using Python 3."""

from datetime import date
from pathlib import Path
import sqlite3
import subprocess
import tempfile
import unittest


EXE = Path(__file__).resolve().parents[1] / "ledger.exe"


class InputTests(unittest.TestCase):
    def cli(self, *lines):
        return subprocess.run(
            [EXE], cwd=self.directory, input="\n".join(lines) + "\n",
            capture_output=True, encoding="utf-8", check=True, timeout=10
        ).stdout

    def rows(self):
        return self.db.execute("SELECT * FROM records ORDER BY id").fetchall()

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        self.assertIn("已添加", self.cli("1", "2000-02-29", "小李", "0", "餐饮", "5.20", "午餐"))
        self.db = sqlite3.connect(self.directory / "data/ledger.db")
        self.addCleanup(self.db.close)
        self.original = [(1, "2000-02-29", "小李", 0, "餐饮", 520, "午餐")]
        self.assertEqual(self.rows(), self.original)

    def test_add_and_filter(self):
        before = date.today().isoformat()
        output = self.cli("1", "", "小陈", "1", "工资", "20", "")
        today = self.rows()[1][1]
        self.assertIn(today, (before, date.today().isoformat()))
        self.assertIn(today, output)
        self.assertEqual(self.rows()[1], (2, today, "小陈", 1, "工资", 2000, ""))
        for command in [("2",), ("3", "", "", "", "", "", "")]:
            listing = self.cli(*command)
            self.assertIn("午餐", listing)
            self.assertIn("工资", listing)
        self.assertIn("记录无效", self.cli("1", "1900-02-29", "A", "1", "B", "1", ""))
        self.assertEqual(len(self.rows()), 2)

    def test_keep_and_change(self):
        output = self.cli("4", "1", "", "", "", "", "", "")
        self.assertIn("已修改", output)
        for value in ("2000-02-29", "小李", "0", "餐饮", "5.20", "午餐"):
            self.assertIn(f"［{value}］", output)
        self.assertEqual(self.rows(), self.original)
        self.cli("4", "1", "", "", "", "", "12.34", "")
        self.assertEqual(self.rows(), [(1, "2000-02-29", "小李", 0, "餐饮", 1234, "午餐")])
        self.cli("4", "1", "", "", "", "", "92233720368547758.07", "")
        self.cli("4", "1", "2024-02-29", "小陈", "1", "工资", "", "")
        self.assertEqual(self.rows(), [(1, "2024-02-29", "小陈", 1, "工资", 2**63 - 1, "午餐")])

    def test_note(self):
        edit = ("4", "1", "", "", "", "", "")
        self.cli(*edit, "1", "")
        self.assertEqual(self.rows(), self.original)
        self.cli(*edit, "1", "2")
        self.assertEqual(self.rows()[0][-1], "2")
        self.cli(*edit, "2")
        self.assertEqual(self.rows(), [self.original[0][:-1] + ("",)])

    def test_rejections(self):
        for index, value in [(0, "2025-02-29"), (1, "　"), (2, "2"), (4, "0"),
                             (4, "-1"), (4, "1.234"), (4, "92233720368547758.08")]:
            fields = ["", "", "", "", "", "2"]
            fields[index] = value
            self.assertIn("记录无效", self.cli("4", "1", *fields))
            self.assertEqual(self.rows(), self.original)
        for fields in [("", "a" * 129), ("", "", "", "", "10", "1", "a" * 1025)]:
            output = self.cli("4", "1", *fields, "2")
            self.assertIn("输入过长", output)
            self.assertIn("午餐", output)
            self.assertEqual(self.rows(), self.original)
        self.cli("4", "1", "", "新成员", "", "", "10", "1")
        self.assertEqual(self.rows(), self.original)

    def test_failed_update(self):
        self.db.execute("CREATE TRIGGER fail AFTER UPDATE ON records "
                        "BEGIN SELECT RAISE(ABORT, 'forced failure'); END")
        output = self.cli("4", "1", "", "", "", "", "10", "2")
        self.assertIn("forced failure", output)
        self.assertNotIn("已修改", output)
        self.assertEqual(self.rows(), self.original)


if __name__ == "__main__":
    unittest.main()
