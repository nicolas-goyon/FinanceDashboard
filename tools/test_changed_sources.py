"""Tests of changed_sources.py: python -m unittest discover -s tools -p "test_*.py" """
import tempfile
import unittest
from pathlib import Path

from changed_sources import select


class SelectTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        for path, text in {
            "src/calc/Loan.h": "",
            "src/calc/Loan.cpp": '#include "Loan.h"\n',
            "src/main.cpp": '#include "calc/Loan.h"\n#include <QString>\n',
            "src/other.cpp": '#include "calc/OtherLoan.h"\n',
        }.items():
            file = self.root / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text, encoding="utf-8")

    def test_a_source_selects_itself(self):
        self.assertEqual(select({"src/other.cpp"}, self.root), ["src/other.cpp"])

    def test_a_header_selects_the_files_that_include_it(self):
        self.assertEqual(select({"src/calc/Loan.h"}, self.root),
                         ["src/calc/Loan.cpp", "src/main.cpp"])

    def test_the_configuration_selects_everything(self):
        self.assertEqual(len(select({".clang-tidy"}, self.root)), 3)

    def test_other_files_select_nothing(self):
        self.assertEqual(select({"README.md", "qml/Main.qml", "tests/a.cpp", "src/deleted.cpp"},
                                self.root), [])


if __name__ == "__main__":
    unittest.main()
