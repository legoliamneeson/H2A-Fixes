"""Generate x64 forwarding proxy stubs + .def for C:\\Windows\\System32\\winhttp.dll."""
import pefile

pe = pefile.PE(r"C:\Windows\System32\winhttp.dll", fast_load=True)
pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
names = [s.name.decode() for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name]

with open("winhttp.def", "w", newline="\r\n") as f:
    f.write("LIBRARY winhttp\nEXPORTS\n")
    for n in names:
        f.write(f"    {n}=wh_stub_{n}\n")

with open("winhttp_tbl.h", "w", newline="\r\n") as f:
    f.write("#pragma once\n")
    f.write(f"#define WH_FWD_COUNT {len(names)}\n")
    f.write("static const char *const g_wh_names[WH_FWD_COUNT] = {\n")
    for n in names:
        f.write(f'    "{n}",\n')
    f.write("};\n")
    f.write('extern "C" void *g_wh_ptrs[WH_FWD_COUNT];\n')
    f.write('extern "C" void *wh_resolve(int idx);\n')

with open("winhttp_fwd.S", "w", newline="\n") as f:
    f.write("    .text\n")
    f.write("    .extern g_wh_ptrs\n")
    f.write("    .extern wh_resolve\n\n")
    for i, n in enumerate(names):
        f.write(f"    .globl wh_stub_{n}\n")
        f.write(f"wh_stub_{n}:\n")
        f.write(f"    movq g_wh_ptrs+{i*8}(%rip), %rax\n")
        f.write(f"    testq %rax, %rax\n")
        f.write(f"    jz .Lres_{i}\n")
        f.write(f"    jmp *%rax\n")
        f.write(f".Lres_{i}:\n")
        f.write(f"    subq $104, %rsp\n")
        f.write(f"    movq %rcx, 32(%rsp)\n")
        f.write(f"    movq %rdx, 40(%rsp)\n")
        f.write(f"    movq %r8,  48(%rsp)\n")
        f.write(f"    movq %r9,  56(%rsp)\n")
        f.write(f"    movups %xmm0, 64(%rsp)\n")
        f.write(f"    movups %xmm1, 80(%rsp)\n")
        f.write(f"    movl ${i}, %ecx\n")
        f.write(f"    call wh_resolve\n")
        f.write(f"    movq 32(%rsp), %rcx\n")
        f.write(f"    movq 40(%rsp), %rdx\n")
        f.write(f"    movq 48(%rsp), %r8\n")
        f.write(f"    movq 56(%rsp), %r9\n")
        f.write(f"    movups 64(%rsp), %xmm0\n")
        f.write(f"    movups 80(%rsp), %xmm1\n")
        f.write(f"    addq $104, %rsp\n")
        f.write(f"    jmp *%rax\n\n")

print(f"Generated {len(names)} winhttp proxy stubs.")
