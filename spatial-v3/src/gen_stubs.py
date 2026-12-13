import os

src_dir = os.path.dirname(os.path.abspath(__file__))
lines = open(os.path.join(src_dir, 'mss64.def')).read().splitlines()
def_out = ['LIBRARY mss64.dll', 'EXPORTS']
asm_out = ['.intel_syntax noprefix', '.text', '.extern mss_resolve_fwd', '.extern g_fwd_ptrs']
names = []

for ln in lines:
    s = ln.strip()
    if not s or s.startswith('LIBRARY') or s.startswith('EXPORTS'):
        continue
    parts = s.split()
    lhs, rhs = parts[0].split('=', 1)
    ord_part = parts[1] if len(parts) > 1 else ''
    if rhs.startswith('mss64_orig.'):
        idx = len(names)
        names.append(lhs)
        def_out.append(f'    {lhs}=Fwd_{lhs} {ord_part}')
        asm_out.append(f'.globl Fwd_{lhs}')
        asm_out.append(f'Fwd_{lhs}:')
        asm_out.append(f'    mov rax, QWORD PTR [rip + g_fwd_ptrs + {idx*8}]')
        asm_out.append(f'    test rax, rax')
        asm_out.append(f'    jz 1f')
        asm_out.append(f'    jmp rax')
        asm_out.append(f'1:')
        asm_out.append(f'    push rcx')
        asm_out.append(f'    push rdx')
        asm_out.append(f'    push r8')
        asm_out.append(f'    push r9')
        asm_out.append(f'    sub rsp, 104')
        asm_out.append(f'    movups [rsp+32], xmm0')
        asm_out.append(f'    movups [rsp+48], xmm1')
        asm_out.append(f'    movups [rsp+64], xmm2')
        asm_out.append(f'    movups [rsp+80], xmm3')
        asm_out.append(f'    mov ecx, {idx}')
        asm_out.append(f'    call mss_resolve_fwd')
        asm_out.append(f'    movups xmm3, [rsp+80]')
        asm_out.append(f'    movups xmm2, [rsp+64]')
        asm_out.append(f'    movups xmm1, [rsp+48]')
        asm_out.append(f'    movups xmm0, [rsp+32]')
        asm_out.append(f'    add rsp, 104')
        asm_out.append(f'    pop r9')
        asm_out.append(f'    pop r8')
        asm_out.append(f'    pop rdx')
        asm_out.append(f'    pop rcx')
        asm_out.append(f'    jmp rax')
    else:
        def_out.append(f'    {s}')

open(os.path.join(src_dir, 'mss64_nofwd.def'), 'w').write('\n'.join(def_out) + '\n')
open(os.path.join(src_dir, 'mss64_fwd.S'), 'w').write('\n'.join(asm_out) + '\n')

c_tbl = [
    f'#define MSS_FWD_COUNT {len(names)}',
    'void *g_fwd_ptrs[MSS_FWD_COUNT];',
    'static const char *g_fwd_names[MSS_FWD_COUNT] = {',
]
for nm in names:
    c_tbl.append(f'    "{nm}",')
c_tbl.append('};')
open(os.path.join(src_dir, 'mss64_fwd_tbl.h'), 'w').write('\n'.join(c_tbl) + '\n')
print(f'Generated {len(names)} zero-forwarder x64 jump stubs!')
