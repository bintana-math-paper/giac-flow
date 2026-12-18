# Rule coverage

Measured with `python3 corpus/steps.py run ... --rules` and `python3 corpus/rules.py` over the ten corpora (486 problems).  The stable identifiers are the lowercase names of the `R_*` rules in `src/steps/steps.cc`; `corpus/rules.py` prints this report from the `steps.jsonl` results.

```text
rules: 379 of 481 used (2881 uses in 464 of 486 problems)
unused (102):
conj absi lcomp srat sgeom psum ratio lnq area disk wash shell surf meet sq
lside freord rdrop csin csback gquotr gfacx gmove tsolvx ball kdiff2 kintg
kintg2 ksubs kint kall krad kterm knone kcoef kder kpoly kadd lrat ratiod
rdivg gdiv kint2 kwadd kfor lratu sctr sctr2 absu icon ipow lpowb llaws kdterm
tlet lcmpi swx kshift kczero kvals gsplit gadd simpt lalt lalt0 laltn zeta
kczero2 lnsplit seqt seql qcpx czk pzstr csroot wgroup cxgrp rfsq rfref rfstr
rfsign pzcj pzir pznot vgiven vang vall vangd vundef cnot cchkn carc clim
ccomp cpart pput pevery pnot psign feq fsolv fex
```
