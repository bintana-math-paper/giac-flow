# Rule coverage

Measured with `python3 corpus/steps.py run ... --rules` and `python3 corpus/rules.py` over the nine corpora (434 problems).  The stable identifiers are the lowercase names of the `R_*` rules in `src/steps/steps.cc`; `corpus/rules.py` prints this report from the `steps.jsonl` results.

```text
rules: 329 of 481 used (2533 uses in 412 of 434 problems)
unused (152):
conj absi linfv lcomp lfrac sdiv srat sgeom psum psumt slim ratio root lnq
cospi area disk wash shell surf meet sq lside adist aswap aadd freord rexcl
rlcd rkeep rdrop rsq rok rbad rnone csin csback syset sytab sydown symul
syread sydiva kfac kcan gquotr gfacx gmove tsolvx tpyth b3flip ball pslt psall
psone kdiff2 kintg kintg2 ksubs kint kall krad kterm knone kcoef kder kpoly
kadd lgeo lrat ratiod rdivg psrada psrad0 rlim1 gdiv kint2 kwadd kfor lratu
sdiv2 sctr sctr2 absu icon ipow kpmul lpowb llaws kwd2 kdterm lgeoi tlet lcmp0
lcmpi swx kshift kczero kvals gsplit gadd simpt lalt lalt0 laltn psumf zeta
kczero2 lnsplit seqt seql qcpx czk pzstr syfac csroot wgroup cxgrp rfsq rfref
rfstr rfsign pzcj pzir pznot vgiven vang vall vangd vundef cnot cchkn carc
clim cap1 cap2 cap3 capy capn ccomp call cnone crng cnocut cpart pput pevery
pnot psign feq fsolv fex
```
