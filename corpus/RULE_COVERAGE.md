# Rule coverage

Measured with `python3 corpus/steps.py run ... --rules` and `python3 corpus/rules.py` over the nine corpora (472 problems).  The stable identifiers are the lowercase names of the `R_*` rules in `src/steps/steps.cc`; `corpus/rules.py` prints this report from the `steps.jsonl` results.

```text
rules: 360 of 481 used (2779 uses in 450 of 472 problems)
unused (121):
conj absi lcomp lfrac srat sgeom psum ratio root lnq cospi area disk wash
shell surf meet sq lside aswap freord rdrop rnone csin csback syset sytab
sydown symul syread sydiva kfac kcan gquotr gfacx gmove tsolvx b3flip ball
psone kdiff2 kintg kintg2 ksubs kint kall krad kterm knone kcoef kder kpoly
kadd lrat ratiod rdivg psrad0 rlim1 gdiv kint2 kwadd kfor lratu sctr sctr2
absu icon ipow lpowb llaws kdterm tlet lcmpi swx kshift kczero kvals gsplit
gadd simpt lalt lalt0 laltn zeta kczero2 lnsplit seqt seql qcpx czk pzstr
syfac csroot wgroup cxgrp rfsq rfref rfstr rfsign pzcj pzir pznot vgiven vang
vall vangd vundef cnot cchkn carc clim capy ccomp cpart pput pevery pnot psign
feq fsolv fex
```
