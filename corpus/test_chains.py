#!/usr/bin/env python3
"""Pure tests for the chain checks, runnable without the engine."""
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from chains import (check, claim_problems, end_problem, first_piece,  # noqa: E402
                    normalized, real_answer, shape_problems, top_op)


class Chain(unittest.TestCase):
    def test_top_op(self):
        self.assertEqual(top_op("dsolve(diff(y,x)=y,y,x)"), "dsolve")
        self.assertEqual(top_op(" solve(x^2=4,x)"), "solve")
        self.assertIsNone(top_op("x+1"))

    def test_first_piece(self):
        self.assertEqual(first_piece("diff(x^2*sin(x),x)"), "x^2*sin(x)")
        self.assertEqual(first_piece("factor(x^2-5x+6)"), "x^2-5x+6")
        self.assertEqual(first_piece("series(exp(x),x,0,4)"), "exp(x)")
        self.assertIsNone(first_piece("x+1"))

    def test_normalized(self):
        self.assertEqual(normalized("x^2-5*x+6"), "x^2-5x+6")
        self.assertEqual(normalized(" 6*x^2 + 9*x "), "6x^2+9x")
        self.assertEqual(normalized("1/(1-0.5*x)"), normalized("1/(1-1/2*x)"))
        self.assertEqual(normalized("0.25*x+1.5"), "1/4x+3/2")

    def test_real_answer(self):
        self.assertTrue(real_answer("x=-1.1673"))
        self.assertTrue(real_answer("x=2, x=3"))
        self.assertFalse(real_answer("x=3*i, x=-3*i"))
        self.assertFalse(real_answer("x=pi/6, x=5*pi/6"))
        self.assertFalse(real_answer("x^2+1"))
        # the desktop Giac's answers
        self.assertTrue(real_answer("list[-1.16730397826]"))
        self.assertTrue(real_answer("[2,3]"))
        self.assertTrue(real_answer("list[1e-3]"))
        self.assertFalse(real_answer("list[3*i,-3*i]"))
        self.assertFalse(real_answer("[pi/6,5*pi/6]"))

    def test_claim_against_a_real_root(self):
        record = {"expr": "solve(x^5-x+1=0,x)", "ok": True, "input": "solve(x^5-x+1=0,x)",
                  "answer": "x=-1.1673",
                  "steps": [{"title": "No real solution from this factor", "math": "x^5-x+1=0"}]}
        self.assertEqual([p[0] for p in claim_problems(record, lambda expr: "0")],
                         ["claim-vs-answer"])

    def test_claim_on_one_factor_of_many(self):
        record = {"expr": "solve(x^3+x^2+x=0,x)", "ok": True,
                  "input": "solve(x^3+x^2+x=0,x)", "answer": "x=0",
                  "steps": [{"title": "No real solution from this factor",
                             "math": "x^2+x+1=0"}]}
        self.assertEqual(claim_problems(record, lambda expr: "1"), [])

    def test_claim_against_complex_roots_is_fine(self):
        record = {"expr": "solve(x^2+9=0,x)", "ok": True, "input": "solve(x^2+9=0,x)",
                  "answer": "x=3*i, x=-3*i",
                  "steps": [{"title": "A square is never negative: no real solution",
                             "math": "x^2=-9"}]}
        self.assertEqual(claim_problems(record, lambda expr: "0"), [])

    def test_dsolve_chain_that_does_not_start_at_dsolve(self):
        record = {"expr": "dsolve(diff(y,x)=y,y,x)", "ok": True,
                  "input": "dsolve(diff(y,x)=y,y,x)", "answer": "0.0",
                  "steps": [{"title": "Compute", "math": "diff(y, x)"},
                            {"title": None, "math": "d*solve(diff(y, x)=y,y,x)=0.0"}]}
        self.assertEqual([p[0] for p in shape_problems(record)], ["wrong-start"])

    def test_integral_chain_starts_at_an_integral(self):
        record = {"expr": "integrate(x*sin(x),x)", "ok": True,
                  "input": "integrate(x*sin(x),x)", "answer": "sin(x)-x*cos(x)",
                  "steps": [{"title": "Integration by parts",
                             "math": "integrate(x*sin(x),x)=(-x*cos(x)+integrate(cos(x),x))"}]}
        self.assertEqual(shape_problems(record), [])

    def test_integral_chain_without_an_integral(self):
        record = {"expr": "integrate(x*sin(x),x)", "ok": True,
                  "input": "integrate(x*sin(x),x)", "answer": "sin(x)-x*cos(x)",
                  "steps": [{"title": "Compute", "math": "diff(x, x)=1"}]}
        self.assertEqual([p[0] for p in shape_problems(record)], ["wrong-start"])

    def test_end_matches_the_answer(self):
        record = {"answer": "sin(x)-x*cos(x)",
                  "steps": [{"title": "Integration by parts",
                             "math": "integrate(x*sin(x),x)=(-x*cos(x)+sin(x))"}]}
        self.assertIsNone(end_problem(record, lambda expr: "0"))
        problem = end_problem(record, lambda expr: "1")
        self.assertEqual(problem[0], "wrong-end")

    def test_end_skips_the_check_line(self):
        record = {"answer": "(x-2)*(x-3)",
                  "steps": [{"title": None, "math": "x^2-5*x+6=(x-2)*(x-3)"},
                            {"title": "Check: multiply the factors",
                             "math": "(x-2)*(x-3)=(x^2-5*x+6)"}]}
        self.assertIsNone(end_problem(record, lambda expr: "0"))

    def test_end_skips_solutions(self):
        record = {"answer": "x=2, x=3",
                  "steps": [{"title": None, "math": "x=(5+1)/2"}]}
        self.assertIsNone(end_problem(record, lambda expr: "1"))

    def test_end_skips_a_list_of_solutions(self):
        record = {"answer": "[]",
                  "steps": [{"title": "The discriminant", "math": "2^2-4*1*5=-16"},
                            {"title": "The discriminant is negative: no real solution",
                             "math": "(-16)<0"}]}
        self.assertIsNone(end_problem(record, lambda expr: "-16"))
        record["answer"] = "list[-1,1]"
        self.assertIsNone(end_problem(record, lambda expr: "1"))

    def test_check_runs_the_shape_and_the_end(self):
        record = {"expr": "integrate(x,x)", "ok": True, "input": "integrate(x,x)",
                  "answer": "x^2/2",
                  "steps": [{"title": "Power rule", "math": "integrate(x,x)=(x^2/2)"}]}
        self.assertEqual(check(record, lambda expr: "0"), [])
        self.assertEqual(check(record, lambda expr: "1")[0][0], "wrong-end")


if __name__ == "__main__":
    unittest.main(verbosity=2)
