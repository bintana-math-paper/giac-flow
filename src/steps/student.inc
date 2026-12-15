// student.inc - the paper's two student operations: dirderiv and tangentplane.
// They sit on top of the core (diff, grad, dot, norm) and are registered as
// Giac functions so the server can give their answers too.
//
// SPDX-License-Identifier: GPL-3.0-or-later

namespace giac {
  extern const unary_function_ptr * const at_dirderiv;
  extern const unary_function_ptr * const at_tangentplane;
}

struct st_ctx_guard {
  const context * old;
  st_ctx_guard(const context * c) : old(ctx_) { ctx_ = c; }
  ~st_ctx_guard() { ctx_ = old; }
};

static NOINL bool st_list(const gen & g, vecteur & out) {
  if (g.type != _VECT || g.subtype == _SEQ__VECT) return false;
  out = *g._VECTptr;
  return !out.empty();
}

static NOINL int st_rank(const gen & n) {
  if (n.type != _IDNT) return 9;
  const char * s = n._IDNTptr->id_name;
  if (s && !s[1]) {
    const char * o = strchr("xyzw", s[0]);
    if (o) return int(o - "xyzw");
  }
  return 9;
}

static NOINL bool st_before(const gen & a, const gen & b) {
  const int ra = st_rank(a), rb = st_rank(b);
  if (ra != rb) return ra < rb;
  return strcmp(a._IDNTptr->id_name, b._IDNTptr->id_name) < 0;
}

static NOINL void st_insert_var(vecteur & v, const gen & n) {
  if (equalposcomp(v, n)) return;
  size_t j = 0;
  while (j < v.size() && !st_before(n, v[j])) ++j;
  v.insert(v.begin() + j, n);
}

static NOINL vecteur st_inferred(const gen & f) {
  vecteur v;
  const vecteur ids = lidnt(f);
  EACH(it, ids) {
    if (it->type != _IDNT) continue;
    const char * s = it->_IDNTptr->id_name;
    if (!strcmp(s, "pi") || !strcmp(s, "e") || !strcmp(s, "i")) continue;
    st_insert_var(v, *it);
  }
  return v;
}

static NOINL bool st_var_names(const gen & g, vecteur & out) {
  vecteur items;
  if (!st_list(g, items)) return false;
  out.clear();
  EACH(it, items) {
    if (it->type != _IDNT) return false;
    out.push_back(*it);
  }
  return !out.empty();
}

static NOINL bool st_real(const gen & g) {
  gen e = ev(g);
  if (is_undef(e) || e.type == _STRNG || is_inf(e) || has_i(e)) return false;
  gen d = flow_undef_on_error([&]{ return evalf_double(e, 1, CTX); });
  if (d.type != _DOUBLE_) return false;
  const double x = d._DOUBLE_val;
  return x == x && x < 1e300 && x > -1e300;
}

static NOINL bool st_numbers(const gen & g, vecteur & out) {
  if (!st_list(g, out)) return false;
  for (size_t i = 0; i < out.size(); ++i) {
    if (!st_real(out[i])) return false;
    out[i] = ev(out[i]);
  }
  return true;
}

static NOINL bool st_point(const gen & g, const vecteur & vars, vecteur & out) {
  vecteur items;
  if (!st_list(g, items) || items.size() != vars.size()) return false;
  out.clear();
  for (size_t i = 0; i < vars.size(); ++i) out.push_back(gen(0));
  std::vector<bool> filled(vars.size(), false);
  for (size_t i = 0; i < items.size(); ++i) {
    gen value = items[i];
    int index = -1;
    if (is(value, at_equal) && arg(value).type == _VECT &&
        arg(value)._VECTptr->size() == 2 && arg(value, 0).type == _IDNT) {
      for (size_t j = 0; j < vars.size(); ++j)
        if (vars[j] == arg(value, 0)) { index = int(j); break; }
      if (index < 0) return false;
      value = arg(value, 1);
    } else {
      index = int(i);
    }
    if (index < 0 || index >= int(vars.size()) || filled[index]) return false;
    if (!st_real(value)) return false;
    out[index] = ev(value);
    filled[index] = true;
  }
  for (size_t i = 0; i < filled.size(); ++i)
    if (!filled[i]) return false;
  return true;
}

static NOINL gen st_partial_at(const gen & f, const vecteur & vars,
                               const vecteur & point, const gen & v) {
  gen at = sub(D(f, v), gen(vars), gen(point));
  if (is_undef(at)) return undef;
  return nrm(ev(at));
}

static NOINL std::string st_vecstr(const vecteur & v) {
  std::string s = "[";
  for (size_t i = 0; i < v.size(); ++i) {
    if (i) s += ",";
    s += pr(v[i]);
  }
  s += "]";
  return s;
}

struct st_dir_t {
  bool ok;
  gen f, length, answer;
  vecteur vars, point, dir, unit, grad;
};

static NOINL st_dir_t st_dir_compute(const gen & args) {
  st_dir_t r;
  r.ok = false;
  r.length = zero;
  r.answer = undef;
  vecteur a;
  if (args.type != _VECT) return r;
  a = *args._VECTptr;
  if (a.size() != 3 && a.size() != 4) return r;
  r.f = a[0];
  if (r.f.is_symb_of_sommet(at_equal)) return r;
  const size_t pi = a.size() == 4 ? 2 : 1;
  if (a.size() == 4) {
    if (!st_var_names(a[1], r.vars)) return r;
  } else {
    r.vars = st_inferred(r.f);
  }
  if (!st_point(a[pi], r.vars, r.point)) return r;
  if (!st_numbers(a[pi + 1], r.dir) || r.dir.size() != r.vars.size()) return r;
  gen len2 = zero;
  for (size_t i = 0; i < r.dir.size(); ++i) len2 = len2 + r.dir[i] * r.dir[i];
  len2 = ev(len2);
  if (is_undef(len2) || is_zero(len2)) return r;
  r.length = nrm(ev(sqrt(len2, CTX)));
  if (!st_real(r.length)) return r;
  for (size_t i = 0; i < r.vars.size(); ++i) {
    const gen at = st_partial_at(r.f, r.vars, r.point, r.vars[i]);
    if (is_undef(at)) return r;
    r.grad.push_back(at);
  }
  gen num = zero;
  for (size_t i = 0; i < r.vars.size(); ++i) {
    const gen ui = nrm(ev(r.dir[i] / r.length));
    r.unit.push_back(ui);
    num = num + r.grad[i] * r.dir[i];
  }
  r.answer = nrm(ev(num / r.length));
  r.ok = !is_undef(r.answer);
  return r;
}

struct st_plane_t {
  bool ok, implicit;
  gen f, F, f0, lhs, rhs, answer;
  vecteur vars, point, grad;
};

static NOINL st_plane_t st_plane_compute(const gen & args) {
  st_plane_t r;
  r.ok = false;
  r.implicit = false;
  r.answer = undef;
  vecteur a;
  if (args.type != _VECT) return r;
  a = *args._VECTptr;
  if (a.size() != 2 && a.size() != 3) return r;
  r.f = a[0];
  if (a.size() == 3) {
    if (!st_var_names(a[1], r.vars)) return r;
  } else {
    r.vars = st_inferred(r.f);
  }
  if (r.vars.size() != 2 && r.vars.size() != 3) return r;
  if (!st_point(a[a.size() - 1], r.vars, r.point)) return r;
  r.implicit = r.vars.size() == 3;
  if (!r.implicit && r.f.is_symb_of_sommet(at_equal)) return r;
  if (r.implicit && r.f.is_symb_of_sommet(at_equal))
    r.F = arg(r.f, 0) - arg(r.f, 1);
  else
    r.F = r.f;
  for (size_t i = 0; i < r.vars.size(); ++i) {
    const gen at = st_partial_at(r.F, r.vars, r.point, r.vars[i]);
    if (is_undef(at)) return r;
    r.grad.push_back(at);
  }
  if (!r.implicit) {
    const gen f0 = ev(sub(r.F, gen(r.vars), gen(r.point)));
    if (is_undef(f0)) return r;
    r.f0 = nrm(f0);
    gen rhs = r.f0;
    for (size_t i = 0; i < r.vars.size(); ++i)
      rhs = rhs + r.grad[i] * (r.vars[i] - r.point[i]);
    r.rhs = nrm(ev(expand(rhs, CTX)));
    r.lhs = txt("z");
  } else {
    gen left = zero, right = zero;
    for (size_t i = 0; i < r.vars.size(); ++i) {
      left = left + r.grad[i] * r.vars[i];
      right = right + r.grad[i] * r.point[i];
    }
    r.lhs = nrm(ev(expand(left, CTX)));
    r.rhs = nrm(ev(right));
  }
  r.answer = SYM2(at_equal, r.lhs, r.rhs);
  r.ok = !is_undef(r.answer);
  return r;
}

static NOINL bool st_steps_dir(const gen & input) {
  if (!input.is_symb_of_sommet(at_dirderiv)) return false;
  const st_dir_t r = st_dir_compute(arg(input));
  if (!r.ok) return false;
  S(r.grad.size() == 2 ? R_S3_GRAD2 : R_S3_GRAD3, txt(st_vecstr(r.grad)));
  S(R_S3_LENGTH, txt("abs(" + st_vecstr(r.dir) + ")=" + pr(r.length)));
  S(R_S3_UNIT, txt("u=" + st_vecstr(r.unit)));
  std::string dot;
  for (size_t i = 0; i < r.grad.size(); ++i) {
    if (i) dot += "+";
    dot += "(" + pr(r.grad[i]) + ")*(" + pr(r.unit[i]) + ")";
  }
  dot += "=" + pr(r.answer);
  S(R_S3_DOT, txt(dot));
  return true;
}

static NOINL bool st_steps_plane(const gen & input) {
  if (!input.is_symb_of_sommet(at_tangentplane)) return false;
  const st_plane_t r = st_plane_compute(arg(input));
  if (!r.ok) return false;
  if (!r.implicit) {
    S(R_S3_VALUE, txt(pr(r.f0)));
    S(R_S3_GRAD2, txt(st_vecstr(r.grad)));
    std::string eq = "z=" + pr(r.f0);
    for (size_t i = 0; i < r.vars.size(); ++i)
      eq += "+(" + pr(r.grad[i]) + ")*(" + pr(r.vars[i]) + "-" +
            pr(r.point[i]) + ")";
    S(R_S3_PLANE2, txt(eq));
  } else {
    S(R_S3_F, txt("F=" + pr(r.F)));
    S(R_S3_GRAD3, txt(st_vecstr(r.grad)));
    std::string eq;
    for (size_t i = 0; i < r.vars.size(); ++i) {
      if (i) eq += "+";
      eq += "(" + pr(r.grad[i]) + ")*(" + pr(r.vars[i]) + "-" +
            pr(r.point[i]) + ")";
    }
    eq += "=0";
    S(R_S3_PLANE3, txt(eq));
  }
  S(R_S3_SIMPLIFY, txt(pr(r.lhs) + "=" + pr(r.rhs)));
  return true;
}

static NOINL bool st_student_steps(const gen & input) {
  if (st_steps_dir(input)) return true;
  return st_steps_plane(input);
}

namespace giac {
  gen _dirderiv(const gen & args, GIAC_CONTEXT) {
    if (args.type == _STRNG && args.subtype == -1) return args;
    const st_ctx_guard guard(contextptr);
    const st_dir_t r = st_dir_compute(args);
    return r.ok ? r.answer : undef;
  }
  static const char _dirderiv_s[] = "dirderiv";
  static define_unary_function_eval(__dirderiv, &_dirderiv, _dirderiv_s);
  define_unary_function_ptr5(at_dirderiv, alias_at_dirderiv, &__dirderiv, 0, true);

  gen _tangentplane(const gen & args, GIAC_CONTEXT) {
    if (args.type == _STRNG && args.subtype == -1) return args;
    const st_ctx_guard guard(contextptr);
    const st_plane_t r = st_plane_compute(args);
    return r.ok ? r.answer : undef;
  }
  static const char _tangentplane_s[] = "tangentplane";
  static define_unary_function_eval(__tangentplane, &_tangentplane, _tangentplane_s);
  define_unary_function_ptr5(at_tangentplane, alias_at_tangentplane, &__tangentplane, 0, true);
}
