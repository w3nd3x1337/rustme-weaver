option casemap:none
EXTERN entry_before:BYTE
EXTERN entry_after:BYTE
EXTERN xmm_canaries:BYTE
EXTERN observed_method:QWORD
EXTERN observed_packet:QWORD
EXTERN observed_encoder:QWORD
EXTERN observed_descriptor:QWORD
EXTERN callback_count:DWORD
.data
saved_stack QWORD 0
saved_thunk QWORD 0
saved_method QWORD 0
saved_packet QWORD 0
saved_skew DWORD 0
.code
capture MACRO target
    mov QWORD PTR [target+0],rax
    mov QWORD PTR [target+8],rcx
    mov QWORD PTR [target+16],rdx
    mov QWORD PTR [target+24],rbx
    mov QWORD PTR [target+32],rbp
    mov QWORD PTR [target+40],rsi
    mov QWORD PTR [target+48],rdi
    mov QWORD PTR [target+56],r8
    mov QWORD PTR [target+64],r9
    mov QWORD PTR [target+72],r10
    mov QWORD PTR [target+80],r11
    mov QWORD PTR [target+88],r12
    mov QWORD PTR [target+96],r13
    mov QWORD PTR [target+104],r14
    mov QWORD PTR [target+112],r15
    pushfq
    pop QWORD PTR [target+120]
    movdqu XMMWORD PTR [target+128],xmm0
    movdqu XMMWORD PTR [target+144],xmm1
    movdqu XMMWORD PTR [target+160],xmm2
    movdqu XMMWORD PTR [target+176],xmm3
    movdqu XMMWORD PTR [target+192],xmm4
    movdqu XMMWORD PTR [target+208],xmm5
    movdqu XMMWORD PTR [target+224],xmm6
    movdqu XMMWORD PTR [target+240],xmm7
    movdqu XMMWORD PTR [target+256],xmm8
    movdqu XMMWORD PTR [target+272],xmm9
    movdqu XMMWORD PTR [target+288],xmm10
    movdqu XMMWORD PTR [target+304],xmm11
    movdqu XMMWORD PTR [target+320],xmm12
    movdqu XMMWORD PTR [target+336],xmm13
    movdqu XMMWORD PTR [target+352],xmm14
    movdqu XMMWORD PTR [target+368],xmm15
    stmxcsr DWORD PTR [target+384]
ENDM
exercise_thunk PROC
    mov saved_thunk,rcx
    mov saved_method,rdx
    mov saved_packet,r8
    mov saved_skew,r9d
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    sub rsp,228h
    fxsave64 [rsp+20h]
    mov saved_stack,rsp
    cmp saved_skew,0
    je aligned
    sub rsp,8
aligned:
    movdqu xmm0,XMMWORD PTR [xmm_canaries+0]
    movdqu xmm1,XMMWORD PTR [xmm_canaries+16]
    movdqu xmm2,XMMWORD PTR [xmm_canaries+32]
    movdqu xmm3,XMMWORD PTR [xmm_canaries+48]
    movdqu xmm4,XMMWORD PTR [xmm_canaries+64]
    movdqu xmm5,XMMWORD PTR [xmm_canaries+80]
    movdqu xmm6,XMMWORD PTR [xmm_canaries+96]
    movdqu xmm7,XMMWORD PTR [xmm_canaries+112]
    movdqu xmm8,XMMWORD PTR [xmm_canaries+128]
    movdqu xmm9,XMMWORD PTR [xmm_canaries+144]
    movdqu xmm10,XMMWORD PTR [xmm_canaries+160]
    movdqu xmm11,XMMWORD PTR [xmm_canaries+176]
    movdqu xmm12,XMMWORD PTR [xmm_canaries+192]
    movdqu xmm13,XMMWORD PTR [xmm_canaries+208]
    movdqu xmm14,XMMWORD PTR [xmm_canaries+224]
    movdqu xmm15,XMMWORD PTR [xmm_canaries+240]
    push 246h
    popfq
    mov rax,101h
    mov rcx,102h
    mov rdx,103h
    mov rbx,saved_method
    mov rbp,105h
    mov rsi,106h
    mov rdi,107h
    mov r8,108h
    mov r9,109h
    mov r10,110h
    mov r11,111h
    mov r12,112h
    mov r13,113h
    mov r14,114h
    mov r15,115h
    capture entry_before
    push saved_packet
    push 22334455h
    push 33445566h
    call QWORD PTR saved_thunk
    mov rsp,saved_stack
    fxrstor64 [rsp+20h]
    add rsp,228h
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
exercise_thunk ENDP
entry_original PROC
    capture entry_after
    ret 24
entry_original ENDP
entry_callback PROC
    mov observed_method,rcx
    mov rax,QWORD PTR [rdx+24]
    mov observed_packet,rax
    mov rax,QWORD PTR [rdx+16]
    mov observed_encoder,rax
    mov rax,QWORD PTR [rdx+8]
    mov observed_descriptor,rax
    inc callback_count
    xor rax,rax
    xor rcx,rcx
    xor rdx,rdx
    xor r8,r8
    xor r9,r9
    xor r10,r10
    xor r11,r11
    pxor xmm0,xmm0
    pxor xmm1,xmm1
    pxor xmm2,xmm2
    pxor xmm3,xmm3
    pxor xmm4,xmm4
    pxor xmm5,xmm5
    ret
entry_callback ENDP
END
