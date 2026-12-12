/* Forwarding stubs for the real system32\version.dll.
   Each exported function jumps through a pointer that DllMain fills in. */
    .intel_syntax noprefix
    .text

.macro STUB name
    .globl \name
\name:
    jmp qword ptr [rip + p_\name]
    .data
    .globl p_\name
p_\name: .quad 0
    .text
.endm

STUB GetFileVersionInfoA
STUB GetFileVersionInfoByHandle
STUB GetFileVersionInfoExA
STUB GetFileVersionInfoExW
STUB GetFileVersionInfoSizeA
STUB GetFileVersionInfoSizeExA
STUB GetFileVersionInfoSizeExW
STUB GetFileVersionInfoSizeW
STUB GetFileVersionInfoW
STUB VerFindFileA
STUB VerFindFileW
STUB VerInstallFileA
STUB VerInstallFileW
STUB VerLanguageNameA
STUB VerLanguageNameW
STUB VerQueryValueA
STUB VerQueryValueW
