#!/usr/bin/env python3
"""Pure tests for the identity checker's splitting, runnable without the engine."""
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from check import (clauses, equalities, free_names, indefinite_integral_var,  # noqa: E402
                   probe_false, zero)


class Split(unittest.TestCase):
    def test_clauses(self):
        self.assertEqual(clauses("a,b"), ["a", "b"])
        self.assertEqual(clauses("f(a,b),c"), ["f(a,b)", "c"])
        self.assertEqual(clauses("[x=1,y=2],z"), ["[x=1,y=2]", "z"])

    def test_equalities(self):
        self.assertEqual(equalities("a=b"), ["a", "b"])
        self.assertIsNone(equalities("a<b"))
        self.assertIsNone(equalities("a>=b"))
        self.assertEqual(equalities("a=b=c"), ["a", "b", "c"])
        self.assertIsNone(equalities("f(a=1,b)"))

    def test_zero(self):
        self.assertTrue(zero("0"))
        self.assertTrue(zero("1e-12"))
        self.assertFalse(zero("1"))
        self.assertFalse(zero("x"))
        self.assertFalse(zero(""))

    def test_free_names_and_integral_var(self):
        self.assertEqual(free_names("diff(x*y+pi,x)"), ["x", "y"])
        self.assertEqual(free_names("sin(x)+e"), ["x"])
        self.assertEqual(indefinite_integral_var("integrate(x^2,x)"), "x")
        self.assertIsNone(indefinite_integral_var("integrate(x^2,x,0,1)"))

    def test_probe_false(self):
        def evaluate(expr, env):
            x = float(env["x"])
            if expr == "x+1":
                return x + 1
            if expr == "x+2":
                return x + 2
            return None

        self.assertTrue(probe_false("x+1", "x+2", evaluate))
        # different free names are a substitution or an equation, not an identity
        self.assertFalse(probe_false("x+1", "4", evaluate))
        # a missing value at a singular point is skipped, not called false
        seen = []

        def singular(expr, env):
            seen.append(expr)
            if expr == "(x^2-1)/(x-1)":
                return None if len(seen) == 1 else float(env["x"]) + 1
            return float(env["x"]) + 1

        self.assertFalse(probe_false("(x^2-1)/(x-1)", "x+1", singular))
        calls = []

        def derivatives(expr, env):
            calls.append(expr)
            return 1.0

        self.assertFalse(probe_false("integrate(x^2,x)", "x^3/3+1", derivatives))
        self.assertTrue(any(call.startswith("diff((integrate") for call in calls))


if __name__ == "__main__":
    unittest.main(verbosity=2)
