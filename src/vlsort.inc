; vlsort.inc - sort of the visible list, run INSIDE a RamWorks bank (2026-11-29)
; Assembled to run at VLCODE; vl_init (a2io.s) copies it to that address of bank
; vl_bank.  It runs with RAMRD and RAMWRT on (opcodes, tables and variables all in
; that aux bank) and ALTZP off: the pointers ptr1..ptr3 are cc65's zero page (main).
; Entries of 6 bytes at VKB: key u32 (little-endian, bytes 0-3) + file index u16 (4-5).
;   VLCODE+0  sort: Shell sort of VN entries by key (returns at once if in order)
;   VLCODE+3  dup:  A/X = first j >= VS with key[j] == key[j+1], or VN if none
;   VLCODE+6  end:  A/X = first j > VS with key[j] != key[VS], or VN
; Equal keys are left in place: atpg.c orders each run of equal keys by the records.

vl_image:
        .org VLCODE
        jmp vs_sort
        jmp vs_dup
        jmp vs_end

vs_sort:
        lda VN+1                ; n < 2: nothing to do
        bne @big
        lda VN
        cmp #2
        bcs @big
        rts
@big:   lda VKB                 ; already in order?  ptr1 = entry j, ptr2 = entry j+1
        sta ptr1
        clc
        adc #6
        sta ptr2
        lda VKB+1
        sta ptr1+1
        adc #0
        sta ptr2+1
        sec                     ; CNT = n - 1
        lda VN
        sbc #1
        sta CNT
        lda VN+1
        sbc #0
        sta CNT+1
@chk:   ldy #3
@c1:    lda (ptr2),y
        cmp (ptr1),y
        bcc vs_shell            ; key[j+1] < key[j]: sort
        bne @ok
        dey
        bpl @c1
@ok:    lda ptr2
        sta ptr1
        clc
        adc #6
        sta ptr2
        lda ptr2+1
        sta ptr1+1
        adc #0
        sta ptr2+1
        lda CNT
        bne @d
        dec CNT+1
@d:     dec CNT
        lda CNT
        ora CNT+1
        bne @chk
        rts

vs_shell:
        ldx #0                  ; first gap < n (the last gap, 1, always is)
@g:     lda vs_gaph,x
        cmp VN+1
        bcc @use
        bne @nx
        lda vs_gapl,x
        cmp VN
        bcc @use
@nx:    inx
        bne @g
@use:   stx GI
vs_pass:
        ldx GI
        sec                     ; CNT = n - gap (values of i)
        lda VN
        sbc vs_gapl,x
        sta CNT
        lda VN+1
        sbc vs_gaph,x
        sta CNT+1
        lda vs_gapl,x           ; G6 = gap * 6 = (gap * 2) * 3
        asl a
        sta G6
        lda vs_gaph,x
        rol a
        sta G6+1
        lda G6
        asl a
        sta IP                  ; (IP used as scratch: gap * 4)
        lda G6+1
        rol a
        sta IP+1
        clc
        lda G6
        adc IP
        sta G6
        lda G6+1
        adc IP+1
        sta G6+1
        clc                     ; LIM = VKB + G6 = address of entry gap; IP = entry i
        lda VKB
        adc G6
        sta LIM
        sta IP
        lda VKB+1
        adc G6+1
        sta LIM+1
        sta IP+1
vs_i:   lda IP                  ; t = entry i, ptr1 = hole
        sta ptr1
        lda IP+1
        sta ptr1+1
        ldy #0
        lda (ptr1),y
        sta T
        iny
        lda (ptr1),y
        sta T+1
        iny
        lda (ptr1),y
        sta T+2
        iny
        lda (ptr1),y
        sta T+3
        iny
        lda (ptr1),y
        sta T+4
        iny
        lda (ptr1),y
        sta T+5
vs_j:   lda ptr1                ; hole below entry gap: done
        cmp LIM
        lda ptr1+1
        sbc LIM+1
        bcc vs_place
        sec                     ; ptr3 = entry j - gap
        lda ptr1
        sbc G6
        sta ptr3
        lda ptr1+1
        sbc G6+1
        sta ptr3+1
        ldy #3                  ; key[j - gap] > t ?
@c:     lda T,y
        cmp (ptr3),y
        bcc @shift
        bne vs_place
        dey
        bpl @c
        bmi vs_place            ; equal: stays
@shift: ldy #0                  ; entry[j] = entry[j - gap]; j -= gap
        lda (ptr3),y
        sta (ptr1),y
        iny
        lda (ptr3),y
        sta (ptr1),y
        iny
        lda (ptr3),y
        sta (ptr1),y
        iny
        lda (ptr3),y
        sta (ptr1),y
        iny
        lda (ptr3),y
        sta (ptr1),y
        iny
        lda (ptr3),y
        sta (ptr1),y
        lda ptr3
        sta ptr1
        lda ptr3+1
        sta ptr1+1
        jmp vs_j
vs_place:
        ldy #0                  ; entry[j] = t
        lda T
        sta (ptr1),y
        iny
        lda T+1
        sta (ptr1),y
        iny
        lda T+2
        sta (ptr1),y
        iny
        lda T+3
        sta (ptr1),y
        iny
        lda T+4
        sta (ptr1),y
        iny
        lda T+5
        sta (ptr1),y
        clc                     ; next i
        lda IP
        adc #6
        sta IP
        bcc @k
        inc IP+1
@k:     lda CNT
        bne @d
        dec CNT+1
@d:     dec CNT
        lda CNT
        ora CNT+1
        beq @np
        jmp vs_i
@np:    inc GI                  ; next gap
        lda GI
        cmp #VS_NGAPS
        bcs @end
        jmp vs_pass
@end:   rts

vs_dup: jsr vs_at
@l:     clc                     ; VS + 1 >= VN: none
        lda VS
        adc #1
        tax
        lda VS+1
        adc #0
        cmp VN+1
        bcc @in
        bne @none
        cpx VN
        bcs @none
@in:    ldy #3
@c:     lda (ptr1),y
        cmp (ptr2),y
        bne @nx
        dey
        bpl @c
        lda VS
        ldx VS+1
        rts
@nx:    inc VS
        bne @n2
        inc VS+1
@n2:    lda ptr2
        sta ptr1
        clc
        adc #6
        sta ptr2
        lda ptr2+1
        sta ptr1+1
        adc #0
        sta ptr2+1
        jmp @l
@none:  lda VN
        ldx VN+1
        rts

vs_at:
        lda VS                  ; ptr1 = entry VS = VKB + VS * 6, ptr2 = entry VS + 1
        asl a
        sta ptr2
        lda VS+1
        rol a
        sta ptr2+1              ; ptr2 = VS * 2
        lda ptr2
        asl a
        sta ptr1
        lda ptr2+1
        rol a
        sta ptr1+1              ; ptr1 = VS * 4
        clc
        lda ptr1
        adc ptr2
        sta ptr1
        lda ptr1+1
        adc ptr2+1
        sta ptr1+1
        clc
        lda ptr1
        adc VKB
        sta ptr1
        lda ptr1+1
        adc VKB+1
        sta ptr1+1
        clc
        lda ptr1
        adc #6
        sta ptr2
        lda ptr1+1
        adc #0
        sta ptr2+1
        rts

vs_end: jsr vs_at                ; ptr1 = entry VS, ptr2 = entry VS + 1
@l:     inc VS
        bne @n
        inc VS+1
@n:     lda VS                  ; VS >= VN: end
        cmp VN
        lda VS+1
        sbc VN+1
        bcs @r
        ldy #3
@c:     lda (ptr1),y
        cmp (ptr2),y
        bne @r
        dey
        bpl @c
        clc                     ; ptr2 += 6 (ptr1 stays on the first entry)
        lda ptr2
        adc #6
        sta ptr2
        bcc @l
        inc ptr2+1
        bne @l
@r:     lda VS
        ldx VS+1
        rts

VS_NGAPS = 10
vs_gapl: .byte <3937, <1750, <701, <301, <132, <57, <23, <10, <4, <1
vs_gaph: .byte >3937, >1750, >701, >301, >132, >57, >23, >10, >4, >1
vl_image_size = * - VLCODE
        .reloc
