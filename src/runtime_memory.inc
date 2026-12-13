/* R15: process-local state, allocated once. No writable executable segment.
 * Ten size classes (64..32768 bytes), 64 KiB slabs, 32-byte block headers.
 * Large requests use the OS directly. The runtime is single-threaded. */
.global asrt_init_memory
asrt_init_memory:
.Lmemory_init:
    mov edi, 4096
    call .Los_map
    test rax, rax
    jz .Linit_failed
    mov r15, rax
    mov qword ptr [r15+96], rsp
    mov rax, rsp
.ifdef AS_WINDOWS
    sub rax, 524288
.else
    sub rax, 4194304
.endif
    mov qword ptr [r15+104], rax
    ret
.Linit_failed:
    mov edi, 5
    xor esi, esi
    jmp .Lerror

/* OS adapter: RDI=bytes, RAX=zero-filled mapping or zero on failure. */
.Los_map:
.ifdef AS_WINDOWS
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 32
    mov rdx, rdi
    xor ecx, ecx
    mov r8d, 0x3000
    mov r9d, 4
    api VirtualAlloc
    mov rsp, rbp
    pop rbp
.else
    mov rsi, rdi
    xor edi, edi
    mov edx, 3
    mov r10d, 34
    mov r8, -1
    xor r9d, r9d
    mov eax, 9
    syscall
    cmp rax, -4095
    jb .Lmap_ok
    xor eax, eax
.Lmap_ok:
.endif
    ret

.global asrt_alloc
asrt_alloc:
.Lalloc:
    push r12
    mov r12, rsi
    test rdi, rdi
    js .Lfatal_bad_alloc
    mov rax, 0x7fffffffffffffdf
    cmp rdi, rax
    ja .Lfatal_bad_alloc
    call .Ltry_alloc
    test rax, rax
    jz .Lfatal_no_memory
    pop r12
    ret
.Lfatal_bad_alloc:
    mov edi, 4
    mov rsi, r12
    jmp .Lerror
.Lfatal_no_memory:
    mov edi, 5
    mov rsi, r12
    jmp .Lerror

/* Same managed header/zeroing/free contract, but never traps on size or OOM.
 * Failure does not consume a free block or increment the live counter. */
.global asrt_try_alloc
asrt_try_alloc:
.Ltry_alloc:
    push r12
    push r13
    push r14
    mov r12, rsi
    mov r13, rdi
    test rdi, rdi
    js .Ltry_alloc_failed
    mov rax, 0x7fffffffffffffdf
    cmp rdi, rax
    ja .Ltry_alloc_failed
    lea rcx, [rdi+32]
    mov edx, 64
    xor r14d, r14d
.Lclass:
    cmp rcx, rdx
    jbe .Lsmall_alloc
    inc r14d
    shl rdx, 1
    cmp r14d, 10
    jb .Lclass
    mov rdi, rcx
    call .Los_map
    test rax, rax
    jz .Ltry_alloc_failed
    lea rcx, [r13+32]
    mov qword ptr [rax], rcx
    mov qword ptr [rax+8], 10
    jmp .Lallocated
.Lsmall_alloc:
    mov rax, qword ptr [r15+r14*8]
    test rax, rax
    jnz .Ltake_free
    mov edi, 65536
    call .Los_map
    test rax, rax
    jz .Ltry_alloc_failed
    mov qword ptr [r15+r14*8], rax
    mov ecx, r14d
    mov edx, 64
    shl rdx, cl
    lea r8, [rax+65536]
.Lcarve:
    mov qword ptr [rax], rdx
    mov qword ptr [rax+8], r14
    lea rcx, [rax+rdx]
    mov qword ptr [rax+16], rcx
    mov qword ptr [rax+24], 0x46524545
    cmp rcx, r8
    je .Lcarve_last
    mov rax, rcx
    jmp .Lcarve
.Lcarve_last:
    mov qword ptr [rax+16], 0
    mov rax, qword ptr [r15+r14*8]
.Ltake_free:
    mov rcx, qword ptr [rax+16]
    mov qword ptr [r15+r14*8], rcx
.Lallocated:
    mov qword ptr [rax+16], r13
    mov qword ptr [rax+24], 0x41534953
    inc qword ptr [r15+80]
    lea r8, [rax+32]
    /* Direct OS mappings are already zero filled. Avoid faulting in every
     * untouched page of a large allocation. Pool reuse still clears bytes,
     * including in debug mode after the free poison. */
    cmp r14d, 10
    je .Lallocation_ready
    mov rdi, r8
    mov rcx, r13
    xor eax, eax
    rep stosb
.Lallocation_ready:
    mov rax, r8
    pop r14
    pop r13
    pop r12
    ret
.Ltry_alloc_failed:
    xor eax, eax
    pop r14
    pop r13
    pop r12
    ret

/* RDI=managed buffer or zero, RSI=new byte count, RDX=site. Keeps the old
 * bytes, zero-fills the new tail and invalidates the old pointer, like C
 * realloc with the managed zeroing contract. Small blocks grow inside their
 * size class; on Linux large mappings grow with mremap, so the kernel moves
 * page tables instead of copying bytes. Otherwise allocate, copy, free. */
.global asrt_realloc
asrt_realloc:
    push rbx
    push r12
    push r13
    push r14
    mov r12, rdx
    mov r13, rdi
    mov r14, rsi
    test rsi, rsi
    js .Lrealloc_bad
    mov rax, 0x7fffffffffffffdf
    cmp rsi, rax
    ja .Lrealloc_bad
    test rdi, rdi
    jz .Lrealloc_fresh
    lea rbx, [rdi-32]
    cmp qword ptr [rbx+24], 0x41534953
    jne .Lrealloc_invalid
    mov rcx, qword ptr [rbx+16]
    cmp rsi, rcx
    jbe .Lrealloc_shrink
    cmp qword ptr [rbx+8], 10
    jae .Lrealloc_large
    lea rax, [rsi+32]
    cmp rax, qword ptr [rbx]
    ja .Lrealloc_move
    lea rdi, [r13+rcx]
    mov rdx, rsi
    sub rdx, rcx
    mov rcx, rdx
    xor eax, eax
    rep stosb
    jmp .Lrealloc_resized
.Lrealloc_shrink:
    /* Bytes past the requested size of a large mapping must stay zero:
     * mremap growth keeps them as they are. */
    lea rdi, [r13+r14]
    sub rcx, r14
    xor eax, eax
    rep stosb
.Lrealloc_resized:
    mov qword ptr [rbx+16], r14
    mov rax, r13
    jmp .Lrealloc_done
.Lrealloc_large:
.ifndef AS_WINDOWS
.ifndef AS_MACOS
    /* Debug mode keeps the freed header readable; moving would unmap it. */
    cmp qword ptr [r15+88], 0
    jne .Lrealloc_move
    mov rdi, rbx
    mov rsi, qword ptr [rbx]
    lea rdx, [r14+32]
    mov r10d, 1  /* MREMAP_MAYMOVE */
    mov eax, 25
    syscall
    cmp rax, -4095
    jae .Lrealloc_move
    lea rcx, [r14+32]
    mov qword ptr [rax], rcx
    mov qword ptr [rax+16], r14
    add rax, 32
    jmp .Lrealloc_done
.endif
.endif
.Lrealloc_move:
    mov rdi, r14
    mov rsi, r12
    call .Ltry_alloc
    test rax, rax
    jz .Lrealloc_no_memory
    mov rdi, rax
    mov rsi, r13
    mov rcx, qword ptr [rbx+16]
    mov r14, rax
    rep movsb
    mov rdi, r13
    call .Lfree
    mov rax, r14
.Lrealloc_done:
    pop r14
    pop r13
    pop r12
    pop rbx
    ret
.Lrealloc_fresh:
    mov rdi, rsi
    mov rsi, r12
    call .Ltry_alloc
    test rax, rax
    jnz .Lrealloc_done
.Lrealloc_no_memory:
    mov edi, 5
    mov rsi, r12
    jmp .Lerror
.Lrealloc_bad:
    mov edi, 4
    mov rsi, r12
    jmp .Lerror
.Lrealloc_invalid:
    mov edi, 12
    xor esi, esi
    jmp .Lerror

.global asrt_free
asrt_free:
.Lfree:
    test rdi, rdi
    jz .Lfree_done
    lea r8, [rdi-32]
    cmp qword ptr [r8+24], 0x41534953
    jne .Linvalid_free
    mov qword ptr [r8+24], 0x46524545
    dec qword ptr [r15+80]
    mov rdx, qword ptr [r8+8]
    cmp rdx, 10
    jae .Lfree_large
    cmp qword ptr [r15+88], 0
    je .Lfree_link
    mov rcx, qword ptr [r8+16]
    mov al, 0xdd
    rep stosb
.Lfree_link:
    mov rcx, qword ptr [r15+rdx*8]
    mov qword ptr [r8+16], rcx
    mov qword ptr [r15+rdx*8], r8
.Lfree_done:
    ret
.Lfree_large:
    /* Keep the freed header readable in debug, but release the payload
     * pages. Poisoning the entire mapping commits even untouched pages. */
    cmp qword ptr [r15+88], 0
    je .Lfree_large_release
.ifdef AS_WINDOWS
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 32
    lea rcx, [r8+4096]
    mov rdx, qword ptr [r8]
    sub rdx, 4096
    mov r8d, 0x4000  /* MEM_DECOMMIT, preserves the reservation and header. */
    api VirtualFree
    mov rsp, rbp
    pop rbp
.else
.ifdef AS_MACOS
    .set ASRT_FREE_HEADER, 16384
.else
    .set ASRT_FREE_HEADER, 4096
.endif
    lea rdi, [r8+ASRT_FREE_HEADER]
    mov rsi, qword ptr [r8]
    sub rsi, ASRT_FREE_HEADER
    mov eax, 11
    syscall
.endif
    ret
.Lfree_large_release:
.ifdef AS_WINDOWS
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 32
    mov rcx, r8
    xor edx, edx
    mov r8d, 0x8000
    api VirtualFree
    mov rsp, rbp
    pop rbp
.else
    mov rdi, r8
    mov rsi, qword ptr [r8]
    mov eax, 11
    syscall
.endif
    ret
.Linvalid_free:
    mov edi, 12
    xor esi, esi
    jmp .Lerror

.global asrt_finish
asrt_finish:
.ifdef AS_WINDOWS
    cmp qword ptr [r15+120], 0
    je .Lfinish_args_done
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 32
    mov rcx, qword ptr [r15+120]
    api LocalFree
    mov qword ptr [r15+120], 0
    mov rsp, rbp
    pop rbp
.Lfinish_args_done:
.endif
    cmp qword ptr [r15+88], 0
    je .Lfinish_done
    mov rdi, qword ptr [r15+80]
    test rdi, rdi
    jz .Lfinish_done
    mov esi, 2
    call .Lprint_int
    mov edi, 10
    mov esi, 2
    call .Lprint_char
    mov edi, 13
    xor esi, esi
    jmp .Lerror
.Lfinish_done:
    ret
