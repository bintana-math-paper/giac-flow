# Rule coverage

Measured with `python3 corpus/steps.py run ... --rules` and `python3 corpus/rules.py` over the six corpora (299 problems).  The stable identifiers are the lowercase names of the `R_*` rules in `src/steps/steps.cc`; `corpus/rules.py` prints this report from the `steps.jsonl` results.

```text
rules: 194 of 481 used (1761 uses in 277 of 299 problems)
unused (287):
expd lnsq pyth conj weier abs absi ftc1 linfv ldne lsqz lcomp lfrac ldom sdiv
srat sgeom psum psumt slim lcmp ratio root lnq cospi losc area disk wash shell
arc arcp surf avg meet sq sgeomd lside adist aswap aadd atrue afalse qone
fsplit fgroup freord fqform rexcl rlcd rkeep rdrop rsq rok rbad rnone csin
csback syset sytab sydown symul syread sydiva kfac kcan pfdiv pfcoef pfsolve
ystd yfrac ymul yadd ysubt yback ysol ynone yinf ypair ytwo ynone3 yinf3 gsame
gexpeq gln gpow gexpf gprodr gquotr gpowr garg gok gbad gnone gsubu gback
gxside gfacx gmove tqs2 tqc1 tqc2 tqt1 tqt2 taxis tsolvx tint trange tdivc
tpyth teach nflip ncrit ntest nline nkeep1 nkeep2 nkeep3 nkeep4 nnone nall
bneg bzero btwo bcase1 bcase2 bbetw b3 b3div b3flip bout ball bnot0 bsol pslt
psall psone kdiff2 kintg kintg2 ksubs kint kall krad kterm knone kcoef kder
kpoly kadd lgeo lrat ratiod rdivg psrada psrad0 rlim1 gdiv kint2 kwadd kfor
lratu sdiv2 sctr sctr2 absu icon ipow kpmul lpowb llaws kwd2 kdterm lgeoi tlet
lcmp0 lcmpi tadd swx kshift kczero kvals gsplit gadd simpt lalt lalt0 laltn
psumf zeta kczero2 lnsplit seqt seql qcpx cz2 cz3 czk pzstr syfac csroot vtcmp
wpsq wsplit wgroup cxsub cxgrp cxcjp rfsq rfref rfstr rfsign pzcj pzir pznot
vgiven vl vdot vcross vmag vtrig vadd vsmul vproj vscal vang vorth vpar vall
vpn vchk vangd vundef vans ctime cnot ctchk ctbad cdir cpar cnpar cint ceq
csolve cchk cchkn cskew cmeet csame cpard cneed cder ceval cline carc clim cso
cap1 cap2 cap3 capy capn cintg cic csubs cpts ccomp call cnone crng cnocut
cpart plet pput psolv pell pcs pevery pnot psign dcond dsolv dout feq fsolv
fex vln
```
