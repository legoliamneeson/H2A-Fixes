    .text
    .extern g_wh_ptrs
    .extern wh_resolve

    .globl wh_stub_DllCanUnloadNow
wh_stub_DllCanUnloadNow:
    movq g_wh_ptrs+0(%rip), %rax
    testq %rax, %rax
    jz .Lres_0
    jmp *%rax
.Lres_0:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $0, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_DllGetClassObject
wh_stub_DllGetClassObject:
    movq g_wh_ptrs+8(%rip), %rax
    testq %rax, %rax
    jz .Lres_1
    jmp *%rax
.Lres_1:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $1, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_Private1
wh_stub_Private1:
    movq g_wh_ptrs+16(%rip), %rax
    testq %rax, %rax
    jz .Lres_2
    jmp *%rax
.Lres_2:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $2, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_SvchostPushServiceGlobals
wh_stub_SvchostPushServiceGlobals:
    movq g_wh_ptrs+24(%rip), %rax
    testq %rax, %rax
    jz .Lres_3
    jmp *%rax
.Lres_3:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $3, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpAddRequestHeaders
wh_stub_WinHttpAddRequestHeaders:
    movq g_wh_ptrs+32(%rip), %rax
    testq %rax, %rax
    jz .Lres_4
    jmp *%rax
.Lres_4:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $4, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpAddRequestHeadersEx
wh_stub_WinHttpAddRequestHeadersEx:
    movq g_wh_ptrs+40(%rip), %rax
    testq %rax, %rax
    jz .Lres_5
    jmp *%rax
.Lres_5:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $5, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpAutoProxySvcMain
wh_stub_WinHttpAutoProxySvcMain:
    movq g_wh_ptrs+48(%rip), %rax
    testq %rax, %rax
    jz .Lres_6
    jmp *%rax
.Lres_6:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $6, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCheckPlatform
wh_stub_WinHttpCheckPlatform:
    movq g_wh_ptrs+56(%rip), %rax
    testq %rax, %rax
    jz .Lres_7
    jmp *%rax
.Lres_7:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $7, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCloseHandle
wh_stub_WinHttpCloseHandle:
    movq g_wh_ptrs+64(%rip), %rax
    testq %rax, %rax
    jz .Lres_8
    jmp *%rax
.Lres_8:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $8, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnect
wh_stub_WinHttpConnect:
    movq g_wh_ptrs+72(%rip), %rax
    testq %rax, %rax
    jz .Lres_9
    jmp *%rax
.Lres_9:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $9, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionDeletePolicyEntries
wh_stub_WinHttpConnectionDeletePolicyEntries:
    movq g_wh_ptrs+80(%rip), %rax
    testq %rax, %rax
    jz .Lres_10
    jmp *%rax
.Lres_10:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $10, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionDeletePolicyEntriesByAppSid
wh_stub_WinHttpConnectionDeletePolicyEntriesByAppSid:
    movq g_wh_ptrs+88(%rip), %rax
    testq %rax, %rax
    jz .Lres_11
    jmp *%rax
.Lres_11:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $11, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionDeleteProxyInfo
wh_stub_WinHttpConnectionDeleteProxyInfo:
    movq g_wh_ptrs+96(%rip), %rax
    testq %rax, %rax
    jz .Lres_12
    jmp *%rax
.Lres_12:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $12, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionFreeNameList
wh_stub_WinHttpConnectionFreeNameList:
    movq g_wh_ptrs+104(%rip), %rax
    testq %rax, %rax
    jz .Lres_13
    jmp *%rax
.Lres_13:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $13, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionFreeProxyInfo
wh_stub_WinHttpConnectionFreeProxyInfo:
    movq g_wh_ptrs+112(%rip), %rax
    testq %rax, %rax
    jz .Lres_14
    jmp *%rax
.Lres_14:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $14, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionFreeProxyList
wh_stub_WinHttpConnectionFreeProxyList:
    movq g_wh_ptrs+120(%rip), %rax
    testq %rax, %rax
    jz .Lres_15
    jmp *%rax
.Lres_15:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $15, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionGetNameList
wh_stub_WinHttpConnectionGetNameList:
    movq g_wh_ptrs+128(%rip), %rax
    testq %rax, %rax
    jz .Lres_16
    jmp *%rax
.Lres_16:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $16, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionGetProxyInfo
wh_stub_WinHttpConnectionGetProxyInfo:
    movq g_wh_ptrs+136(%rip), %rax
    testq %rax, %rax
    jz .Lres_17
    jmp *%rax
.Lres_17:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $17, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionGetProxyList
wh_stub_WinHttpConnectionGetProxyList:
    movq g_wh_ptrs+144(%rip), %rax
    testq %rax, %rax
    jz .Lres_18
    jmp *%rax
.Lres_18:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $18, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionOnlyConvert
wh_stub_WinHttpConnectionOnlyConvert:
    movq g_wh_ptrs+152(%rip), %rax
    testq %rax, %rax
    jz .Lres_19
    jmp *%rax
.Lres_19:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $19, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionOnlyReceive
wh_stub_WinHttpConnectionOnlyReceive:
    movq g_wh_ptrs+160(%rip), %rax
    testq %rax, %rax
    jz .Lres_20
    jmp *%rax
.Lres_20:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $20, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionOnlySend
wh_stub_WinHttpConnectionOnlySend:
    movq g_wh_ptrs+168(%rip), %rax
    testq %rax, %rax
    jz .Lres_21
    jmp *%rax
.Lres_21:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $21, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionSetPolicyEntries
wh_stub_WinHttpConnectionSetPolicyEntries:
    movq g_wh_ptrs+176(%rip), %rax
    testq %rax, %rax
    jz .Lres_22
    jmp *%rax
.Lres_22:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $22, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionSetProxyInfo
wh_stub_WinHttpConnectionSetProxyInfo:
    movq g_wh_ptrs+184(%rip), %rax
    testq %rax, %rax
    jz .Lres_23
    jmp *%rax
.Lres_23:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $23, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpConnectionUpdateIfIndexTable
wh_stub_WinHttpConnectionUpdateIfIndexTable:
    movq g_wh_ptrs+192(%rip), %rax
    testq %rax, %rax
    jz .Lres_24
    jmp *%rax
.Lres_24:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $24, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCrackUrl
wh_stub_WinHttpCrackUrl:
    movq g_wh_ptrs+200(%rip), %rax
    testq %rax, %rax
    jz .Lres_25
    jmp *%rax
.Lres_25:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $25, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCreateProxyList
wh_stub_WinHttpCreateProxyList:
    movq g_wh_ptrs+208(%rip), %rax
    testq %rax, %rax
    jz .Lres_26
    jmp *%rax
.Lres_26:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $26, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCreateProxyManager
wh_stub_WinHttpCreateProxyManager:
    movq g_wh_ptrs+216(%rip), %rax
    testq %rax, %rax
    jz .Lres_27
    jmp *%rax
.Lres_27:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $27, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCreateProxyResolver
wh_stub_WinHttpCreateProxyResolver:
    movq g_wh_ptrs+224(%rip), %rax
    testq %rax, %rax
    jz .Lres_28
    jmp *%rax
.Lres_28:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $28, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCreateProxyResult
wh_stub_WinHttpCreateProxyResult:
    movq g_wh_ptrs+232(%rip), %rax
    testq %rax, %rax
    jz .Lres_29
    jmp *%rax
.Lres_29:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $29, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCreateUiCompatibleProxyString
wh_stub_WinHttpCreateUiCompatibleProxyString:
    movq g_wh_ptrs+240(%rip), %rax
    testq %rax, %rax
    jz .Lres_30
    jmp *%rax
.Lres_30:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $30, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpCreateUrl
wh_stub_WinHttpCreateUrl:
    movq g_wh_ptrs+248(%rip), %rax
    testq %rax, %rax
    jz .Lres_31
    jmp *%rax
.Lres_31:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $31, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpDetectAutoProxyConfigUrl
wh_stub_WinHttpDetectAutoProxyConfigUrl:
    movq g_wh_ptrs+256(%rip), %rax
    testq %rax, %rax
    jz .Lres_32
    jmp *%rax
.Lres_32:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $32, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpFreeProxyResult
wh_stub_WinHttpFreeProxyResult:
    movq g_wh_ptrs+264(%rip), %rax
    testq %rax, %rax
    jz .Lres_33
    jmp *%rax
.Lres_33:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $33, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpFreeProxyResultEx
wh_stub_WinHttpFreeProxyResultEx:
    movq g_wh_ptrs+272(%rip), %rax
    testq %rax, %rax
    jz .Lres_34
    jmp *%rax
.Lres_34:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $34, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpFreeProxySettings
wh_stub_WinHttpFreeProxySettings:
    movq g_wh_ptrs+280(%rip), %rax
    testq %rax, %rax
    jz .Lres_35
    jmp *%rax
.Lres_35:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $35, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpFreeProxySettingsEx
wh_stub_WinHttpFreeProxySettingsEx:
    movq g_wh_ptrs+288(%rip), %rax
    testq %rax, %rax
    jz .Lres_36
    jmp *%rax
.Lres_36:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $36, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpFreeQueryConnectionGroupResult
wh_stub_WinHttpFreeQueryConnectionGroupResult:
    movq g_wh_ptrs+296(%rip), %rax
    testq %rax, %rax
    jz .Lres_37
    jmp *%rax
.Lres_37:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $37, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetDefaultProxyConfiguration
wh_stub_WinHttpGetDefaultProxyConfiguration:
    movq g_wh_ptrs+304(%rip), %rax
    testq %rax, %rax
    jz .Lres_38
    jmp *%rax
.Lres_38:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $38, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetIEProxyConfigForCurrentUser
wh_stub_WinHttpGetIEProxyConfigForCurrentUser:
    movq g_wh_ptrs+312(%rip), %rax
    testq %rax, %rax
    jz .Lres_39
    jmp *%rax
.Lres_39:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $39, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxyForUrl
wh_stub_WinHttpGetProxyForUrl:
    movq g_wh_ptrs+320(%rip), %rax
    testq %rax, %rax
    jz .Lres_40
    jmp *%rax
.Lres_40:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $40, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxyForUrlEx
wh_stub_WinHttpGetProxyForUrlEx:
    movq g_wh_ptrs+328(%rip), %rax
    testq %rax, %rax
    jz .Lres_41
    jmp *%rax
.Lres_41:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $41, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxyForUrlEx2
wh_stub_WinHttpGetProxyForUrlEx2:
    movq g_wh_ptrs+336(%rip), %rax
    testq %rax, %rax
    jz .Lres_42
    jmp *%rax
.Lres_42:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $42, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxyForUrlHvsi
wh_stub_WinHttpGetProxyForUrlHvsi:
    movq g_wh_ptrs+344(%rip), %rax
    testq %rax, %rax
    jz .Lres_43
    jmp *%rax
.Lres_43:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $43, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxyResult
wh_stub_WinHttpGetProxyResult:
    movq g_wh_ptrs+352(%rip), %rax
    testq %rax, %rax
    jz .Lres_44
    jmp *%rax
.Lres_44:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $44, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxyResultEx
wh_stub_WinHttpGetProxyResultEx:
    movq g_wh_ptrs+360(%rip), %rax
    testq %rax, %rax
    jz .Lres_45
    jmp *%rax
.Lres_45:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $45, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxySettingsEx
wh_stub_WinHttpGetProxySettingsEx:
    movq g_wh_ptrs+368(%rip), %rax
    testq %rax, %rax
    jz .Lres_46
    jmp *%rax
.Lres_46:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $46, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxySettingsResultEx
wh_stub_WinHttpGetProxySettingsResultEx:
    movq g_wh_ptrs+376(%rip), %rax
    testq %rax, %rax
    jz .Lres_47
    jmp *%rax
.Lres_47:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $47, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetProxySettingsVersion
wh_stub_WinHttpGetProxySettingsVersion:
    movq g_wh_ptrs+384(%rip), %rax
    testq %rax, %rax
    jz .Lres_48
    jmp *%rax
.Lres_48:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $48, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpGetTunnelSocket
wh_stub_WinHttpGetTunnelSocket:
    movq g_wh_ptrs+392(%rip), %rax
    testq %rax, %rax
    jz .Lres_49
    jmp *%rax
.Lres_49:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $49, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpOpen
wh_stub_WinHttpOpen:
    movq g_wh_ptrs+400(%rip), %rax
    testq %rax, %rax
    jz .Lres_50
    jmp *%rax
.Lres_50:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $50, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpOpenRequest
wh_stub_WinHttpOpenRequest:
    movq g_wh_ptrs+408(%rip), %rax
    testq %rax, %rax
    jz .Lres_51
    jmp *%rax
.Lres_51:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $51, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpPacJsWorkerMain
wh_stub_WinHttpPacJsWorkerMain:
    movq g_wh_ptrs+416(%rip), %rax
    testq %rax, %rax
    jz .Lres_52
    jmp *%rax
.Lres_52:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $52, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpProbeConnectivity
wh_stub_WinHttpProbeConnectivity:
    movq g_wh_ptrs+424(%rip), %rax
    testq %rax, %rax
    jz .Lres_53
    jmp *%rax
.Lres_53:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $53, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpProtocolCompleteUpgrade
wh_stub_WinHttpProtocolCompleteUpgrade:
    movq g_wh_ptrs+432(%rip), %rax
    testq %rax, %rax
    jz .Lres_54
    jmp *%rax
.Lres_54:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $54, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpProtocolReceive
wh_stub_WinHttpProtocolReceive:
    movq g_wh_ptrs+440(%rip), %rax
    testq %rax, %rax
    jz .Lres_55
    jmp *%rax
.Lres_55:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $55, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpProtocolSend
wh_stub_WinHttpProtocolSend:
    movq g_wh_ptrs+448(%rip), %rax
    testq %rax, %rax
    jz .Lres_56
    jmp *%rax
.Lres_56:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $56, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpQueryAuthSchemes
wh_stub_WinHttpQueryAuthSchemes:
    movq g_wh_ptrs+456(%rip), %rax
    testq %rax, %rax
    jz .Lres_57
    jmp *%rax
.Lres_57:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $57, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpQueryConnectionGroup
wh_stub_WinHttpQueryConnectionGroup:
    movq g_wh_ptrs+464(%rip), %rax
    testq %rax, %rax
    jz .Lres_58
    jmp *%rax
.Lres_58:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $58, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpQueryDataAvailable
wh_stub_WinHttpQueryDataAvailable:
    movq g_wh_ptrs+472(%rip), %rax
    testq %rax, %rax
    jz .Lres_59
    jmp *%rax
.Lres_59:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $59, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpQueryHeaders
wh_stub_WinHttpQueryHeaders:
    movq g_wh_ptrs+480(%rip), %rax
    testq %rax, %rax
    jz .Lres_60
    jmp *%rax
.Lres_60:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $60, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpQueryHeadersEx
wh_stub_WinHttpQueryHeadersEx:
    movq g_wh_ptrs+488(%rip), %rax
    testq %rax, %rax
    jz .Lres_61
    jmp *%rax
.Lres_61:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $61, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpQueryOption
wh_stub_WinHttpQueryOption:
    movq g_wh_ptrs+496(%rip), %rax
    testq %rax, %rax
    jz .Lres_62
    jmp *%rax
.Lres_62:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $62, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpReadData
wh_stub_WinHttpReadData:
    movq g_wh_ptrs+504(%rip), %rax
    testq %rax, %rax
    jz .Lres_63
    jmp *%rax
.Lres_63:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $63, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpReadDataEx
wh_stub_WinHttpReadDataEx:
    movq g_wh_ptrs+512(%rip), %rax
    testq %rax, %rax
    jz .Lres_64
    jmp *%rax
.Lres_64:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $64, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpReadProxySettings
wh_stub_WinHttpReadProxySettings:
    movq g_wh_ptrs+520(%rip), %rax
    testq %rax, %rax
    jz .Lres_65
    jmp *%rax
.Lres_65:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $65, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpReadProxySettingsHvsi
wh_stub_WinHttpReadProxySettingsHvsi:
    movq g_wh_ptrs+528(%rip), %rax
    testq %rax, %rax
    jz .Lres_66
    jmp *%rax
.Lres_66:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $66, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpReceiveResponse
wh_stub_WinHttpReceiveResponse:
    movq g_wh_ptrs+536(%rip), %rax
    testq %rax, %rax
    jz .Lres_67
    jmp *%rax
.Lres_67:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $67, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpRefreshProxySettings
wh_stub_WinHttpRefreshProxySettings:
    movq g_wh_ptrs+544(%rip), %rax
    testq %rax, %rax
    jz .Lres_68
    jmp *%rax
.Lres_68:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $68, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpRegisterProxyChangeNotification
wh_stub_WinHttpRegisterProxyChangeNotification:
    movq g_wh_ptrs+552(%rip), %rax
    testq %rax, %rax
    jz .Lres_69
    jmp *%rax
.Lres_69:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $69, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpResetAutoProxy
wh_stub_WinHttpResetAutoProxy:
    movq g_wh_ptrs+560(%rip), %rax
    testq %rax, %rax
    jz .Lres_70
    jmp *%rax
.Lres_70:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $70, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpResolverGetProxyForUrl
wh_stub_WinHttpResolverGetProxyForUrl:
    movq g_wh_ptrs+568(%rip), %rax
    testq %rax, %rax
    jz .Lres_71
    jmp *%rax
.Lres_71:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $71, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSaveProxyCredentials
wh_stub_WinHttpSaveProxyCredentials:
    movq g_wh_ptrs+576(%rip), %rax
    testq %rax, %rax
    jz .Lres_72
    jmp *%rax
.Lres_72:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $72, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSendRequest
wh_stub_WinHttpSendRequest:
    movq g_wh_ptrs+584(%rip), %rax
    testq %rax, %rax
    jz .Lres_73
    jmp *%rax
.Lres_73:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $73, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetCredentials
wh_stub_WinHttpSetCredentials:
    movq g_wh_ptrs+592(%rip), %rax
    testq %rax, %rax
    jz .Lres_74
    jmp *%rax
.Lres_74:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $74, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetDefaultProxyConfiguration
wh_stub_WinHttpSetDefaultProxyConfiguration:
    movq g_wh_ptrs+600(%rip), %rax
    testq %rax, %rax
    jz .Lres_75
    jmp *%rax
.Lres_75:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $75, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetOption
wh_stub_WinHttpSetOption:
    movq g_wh_ptrs+608(%rip), %rax
    testq %rax, %rax
    jz .Lres_76
    jmp *%rax
.Lres_76:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $76, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetProxySettingsPerUser
wh_stub_WinHttpSetProxySettingsPerUser:
    movq g_wh_ptrs+616(%rip), %rax
    testq %rax, %rax
    jz .Lres_77
    jmp *%rax
.Lres_77:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $77, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetSecureLegacyServersAppCompat
wh_stub_WinHttpSetSecureLegacyServersAppCompat:
    movq g_wh_ptrs+624(%rip), %rax
    testq %rax, %rax
    jz .Lres_78
    jmp *%rax
.Lres_78:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $78, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetStatusCallback
wh_stub_WinHttpSetStatusCallback:
    movq g_wh_ptrs+632(%rip), %rax
    testq %rax, %rax
    jz .Lres_79
    jmp *%rax
.Lres_79:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $79, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpSetTimeouts
wh_stub_WinHttpSetTimeouts:
    movq g_wh_ptrs+640(%rip), %rax
    testq %rax, %rax
    jz .Lres_80
    jmp *%rax
.Lres_80:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $80, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpTimeFromSystemTime
wh_stub_WinHttpTimeFromSystemTime:
    movq g_wh_ptrs+648(%rip), %rax
    testq %rax, %rax
    jz .Lres_81
    jmp *%rax
.Lres_81:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $81, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpTimeToSystemTime
wh_stub_WinHttpTimeToSystemTime:
    movq g_wh_ptrs+656(%rip), %rax
    testq %rax, %rax
    jz .Lres_82
    jmp *%rax
.Lres_82:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $82, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpUnregisterProxyChangeNotification
wh_stub_WinHttpUnregisterProxyChangeNotification:
    movq g_wh_ptrs+664(%rip), %rax
    testq %rax, %rax
    jz .Lres_83
    jmp *%rax
.Lres_83:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $83, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWebSocketClose
wh_stub_WinHttpWebSocketClose:
    movq g_wh_ptrs+672(%rip), %rax
    testq %rax, %rax
    jz .Lres_84
    jmp *%rax
.Lres_84:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $84, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWebSocketCompleteUpgrade
wh_stub_WinHttpWebSocketCompleteUpgrade:
    movq g_wh_ptrs+680(%rip), %rax
    testq %rax, %rax
    jz .Lres_85
    jmp *%rax
.Lres_85:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $85, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWebSocketQueryCloseStatus
wh_stub_WinHttpWebSocketQueryCloseStatus:
    movq g_wh_ptrs+688(%rip), %rax
    testq %rax, %rax
    jz .Lres_86
    jmp *%rax
.Lres_86:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $86, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWebSocketReceive
wh_stub_WinHttpWebSocketReceive:
    movq g_wh_ptrs+696(%rip), %rax
    testq %rax, %rax
    jz .Lres_87
    jmp *%rax
.Lres_87:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $87, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWebSocketSend
wh_stub_WinHttpWebSocketSend:
    movq g_wh_ptrs+704(%rip), %rax
    testq %rax, %rax
    jz .Lres_88
    jmp *%rax
.Lres_88:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $88, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWebSocketShutdown
wh_stub_WinHttpWebSocketShutdown:
    movq g_wh_ptrs+712(%rip), %rax
    testq %rax, %rax
    jz .Lres_89
    jmp *%rax
.Lres_89:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $89, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWriteData
wh_stub_WinHttpWriteData:
    movq g_wh_ptrs+720(%rip), %rax
    testq %rax, %rax
    jz .Lres_90
    jmp *%rax
.Lres_90:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $90, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax

    .globl wh_stub_WinHttpWriteProxySettings
wh_stub_WinHttpWriteProxySettings:
    movq g_wh_ptrs+728(%rip), %rax
    testq %rax, %rax
    jz .Lres_91
    jmp *%rax
.Lres_91:
    subq $104, %rsp
    movq %rcx, 32(%rsp)
    movq %rdx, 40(%rsp)
    movq %r8,  48(%rsp)
    movq %r9,  56(%rsp)
    movups %xmm0, 64(%rsp)
    movups %xmm1, 80(%rsp)
    movl $91, %ecx
    call wh_resolve
    movq 32(%rsp), %rcx
    movq 40(%rsp), %rdx
    movq 48(%rsp), %r8
    movq 56(%rsp), %r9
    movups 64(%rsp), %xmm0
    movups 80(%rsp), %xmm1
    addq $104, %rsp
    jmp *%rax
