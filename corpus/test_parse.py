#!/usr/bin/env python3
"""Parser tests for the stage 1 contract, runnable without the external engine."""
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from steps import parse_output  # noqa: E402


def load(name):
    return parse_output((HERE / "golden" / name).read_text(encoding="utf-8"))


class ParseGolden(unittest.TestCase):
    def test_parts(self):
        r = load("parts.txt")
        self.assertTrue(r["ok"])
        self.assertEqual(len(r["steps"]), 5)
        self.assertEqual(r["steps"][0]["title"], "Integration by parts")
        self.assertEqual(r["steps"][0]["depth"], 0)
        self.assertIsNone(r["steps"][1]["title"])
        self.assertEqual(r["steps"][3]["title"], "Known integral")
        self.assertEqual(r["steps"][3]["depth"], 1)
        self.assertTrue(r["answer"].startswith("sin(x)"))

    def test_lhopital(self):
        r = load("lhopital.txt")
        self.assertTrue(r["ok"])
        self.assertEqual(len(r["steps"]), 10)
        self.assertEqual(r["steps"][0]["title"], "Write the power with e")
        self.assertIsNone(r["steps"][-1]["title"])
        self.assertTrue(r["answer"].startswith("e"))

    def test_factor_title_with_a_colon(self):
        r = load("factor.txt")
        self.assertTrue(r["ok"])
        self.assertEqual(len(r["steps"]), 3)
        self.assertEqual(r["steps"][0]["title"], "Two numbers: product c, sum b")
        self.assertEqual(r["steps"][2]["title"], "Check: multiply the factors")
        # the colon inside the title must not split it or drop the step
        self.assertFalse(r["noise"])

    def test_nested_depth(self):
        r = load("nested.txt")
        self.assertTrue(r["ok"])
        self.assertEqual(len(r["steps"]), 39)
        self.assertEqual(r["steps"][0]["title"], "Partial fractions")
        self.assertGreaterEqual(max(s["depth"] for s in r["steps"]), 2)

    def test_no_steps(self):
        r = load("nosteps.txt")
        self.assertFalse(r["ok"])
        self.assertEqual(r["steps"], [])
        self.assertTrue(r["answer"].startswith("integrate("))

    def test_rule_lines(self):
        r = parse_output("== x   [ok, 1 steps, 0 ms]\n"
                         "  Power rule:  diff(x^2,x)=2*x\n"
                         "    @rule powd\n"
                         "   FlowCE answer: 2*x\n")
        self.assertEqual(r["rules"], ["powd"])
        self.assertEqual(r["steps"][0]["rule"], "powd")
        self.assertEqual(r["noise"], [])


if __name__ == "__main__":
    unittest.main(verbosity=2)
