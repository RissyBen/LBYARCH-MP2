; =============================================================================
; File: accel.asm
; Course: LBYARCH - x86-64 SIMD Programming Assignment (MP2)
; Description:
;   Computes integer acceleration values (in m/s^2) for Y cars stored in a
;   contiguous Y x 3 single-precision floating-point matrix:
;       Row i = [ Vi (km/h), Vf (km/h), T (s) ]
;
;   Formula:
;       dV_ms = ((Vf - Vi) * 1000.0f) / 3600.0f
;       accel = dV_ms / T
;       output[i] = cvtss2si(accel)   ; IEEE-754 round-to-nearest-even
;
; Windows x64 Calling Convention:
;   RCX (ECX) -> int rows          (Y, number of cars)
;   RDX       -> const float *mat  (pointer to Y x 3 float matrix)
;   R8        -> int *output       (pointer to Y-element int output array)
;
; Scalar SIMD Registers Used:
;   XMM0 -> Initial velocity Vi (km/h)
;   XMM1 -> Final velocity Vf, delta-V, velocity in m/s, acceleration in m/s^2
;   XMM2 -> Elapsed time T (seconds)
;   XMM3 -> Conversion constant 1000.0f (m per km)
;   XMM4 -> Conversion constant 3600.0f (s per hour)
; =============================================================================

default rel

section .rdata
    align 4
    KM_TO_M     dd 1000.0               ; 1 km = 1000 m (single-precision float)
    HR_TO_SEC   dd 3600.0               ; 1 hr = 3600 s (single-precision float)

section .text
    global compute_acceleration_asm

compute_acceleration_asm:
    push rbp
    mov rbp, rsp

    ; Guard against non-positive row counts (rows <= 0)
    test ecx, ecx
    jle .done

    ; Load unit-conversion constants into scalar SIMD registers once
    movss xmm3, [KM_TO_M]               ; xmm3 = 1000.0f
    movss xmm4, [HR_TO_SEC]             ; xmm4 = 3600.0f

    xor r9d, r9d                        ; r9d = i = 0 (car row index)

.row_loop:
    ; Load single-precision inputs for row i: [Vi, Vf, T]
    movss xmm0, [rdx]                   ; xmm0 = Vi (km/h)
    movss xmm1, [rdx + 4]               ; xmm1 = Vf (km/h)
    movss xmm2, [rdx + 8]               ; xmm2 = T  (s)

    ; Step 1: Compute change in velocity in km/h: (Vf - Vi)
    subss xmm1, xmm0                    ; xmm1 = Vf - Vi (km/h)

    ; Step 2: Convert velocity from km/h to m/s: (dV * 1000.0f) / 3600.0f
    mulss xmm1, xmm3                    ; xmm1 = (Vf - Vi) * 1000.0f
    divss xmm1, xmm4                    ; xmm1 = ((Vf - Vi) * 1000.0f) / 3600.0f (m/s)

    ; Step 3: Compute acceleration in m/s^2: dV_ms / T
    divss xmm1, xmm2                    ; xmm1 = acceleration (m/s^2)

    ; Step 4: Convert single-precision float acceleration to 32-bit integer
    cvtss2si eax, xmm1                  ; eax = round-to-nearest-even(xmm1)
    mov [r8], eax                       ; output[i] = eax

    ; Advance pointers to next row (3 floats = 12 bytes, 1 int = 4 bytes)
    add rdx, 12
    add r8, 4

    inc r9d
    cmp r9d, ecx
    jl .row_loop

.done:
    pop rbp
    ret
