"""Generate compact C++ stable rational realization from fit_reduced output."""
import json,sys
from pathlib import Path
data=json.loads(Path(sys.argv[1]).read_text())
lines=['#pragma once','// Generated from settled 200/208 circuit Jacobians. See fit_reduced.py.',
       'namespace mkii::native::reduced {',
       'struct Mode { double pr, pi, rr, ri; };']
for k,v in data.items():
    modes=[]
    for p,r in zip(v['poles'],v['residues']):
        if p[1]<0:continue
        modes.append((*p,*r))
    lines.append('inline constexpr double '+k+'_direct = '+repr(v['direct'])+';')
    lines.append('inline constexpr Mode '+k+'[] = {')
    for m in modes:lines.append('    {'+', '.join(format(x,'.17g') for x in m)+'},')
    lines.append('};')
lines.append('}')
Path(sys.argv[2]).write_text('\n'.join(lines)+'\n')
