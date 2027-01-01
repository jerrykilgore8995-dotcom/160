* Original meter amplifier, calibration network and three-position switch topology.
* Coil resistance and mechanical ballistics not specified; 1k is placeholder to be measured.
* Mode 0=input, 1=output, 2=gain change. Use 1 mOhm closed, 1e12 open.
R51A VP M51 {max(1,50000*(1-MOFF))}
R51B M51 VN {max(1,50000*MOFF)}
R52 M51 METERN 4.7meg
R54 METERN M56 200k
R56A 0 M56 {max(1,50000*MCAL)}
R56B M56 METERFB {max(1,50000*(1-MCAL))}
R55 METERN METERFB 100k
XC17 METERN M59 CAP_PHYS C=.47u ESR={CAP_ESR_TANT}
R59A 0 M59 {max(1,50000*MRESP)}
R59B M59 METERFB {max(1,50000*(1-MRESP))}
XOA4B METERP METERN VP VN METERDRV TL082
R57 METERDRV METERFB 4.7k
R60 METERFB MCOIL 270
RCOIL MCOIL 0 {COILR}
R62A VP M62 {max(1,50000*(1-MZERO))}
R62B M62 VN {max(1,50000*MZERO)}
R61 M62 METERP 1.5meg
R58 METERP 0 90.9k
R102 METERP 0 {R102SEL}
R79 LEVEL M79 10k
R53 M79 METERP 1k
* Switch-contact interpretation: verify against factory meter calibration.
RS2G METERP 0 {MMODE==2 ? .001 : 1e12}
RS2L METERP M79 {MMODE==2 ? 1e12 : .001}
R49 METERN M49 1.24meg
RS2O M49 MAKEUP {MMODE==1 ? .001 : 1e12}
RS2OG M49 0 {MMODE==1 ? 1e12 : .001}
R50 METERN M50 10k
RS2D M50 DRIVE {MMODE==0 ? 1e12 : .001}
RS2DG M50 0 {MMODE==0 ? .001 : 1e12}
