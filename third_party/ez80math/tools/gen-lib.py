# Copyright (C) 2026 Tobias Erichsen
# SPDX-License-Identifier: MIT
from pathlib import Path
import sys
out=Path(sys.argv[1]); out.mkdir(parents=True,exist_ok=True)
for file,names in [('project_d.s',{'_ezm_project_asm_d':'_ezm_project'}),('q14.s',{'_ezm_q14_asm_b':'_ezm_q14'}),('mul16_c.s',{'_ezm_mul16_asm_c':'_ezm_mul16'}),('fused_asm.s',{'_asm_mul_q14':'_ezm_mul_q14','_asm_madd_q14':'_ezm_madd_q14','_asm_msub_q14':'_ezm_msub_q14'})]:
    s=Path('src',file).read_text()
    if file=='q14.s': s=s[:s.index('.globl')]+s[s.index('.globl _ezm_q14_asm_b'):]
    for a,b in names.items(): s=s.replace(a,b)
    (out/file).write_text(s)
