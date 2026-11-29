; vlbuild.inc - build of the visible list from the file records (2026-11-29)
; Included by a2io.s (and by the sim65 test).  Runs in main RAM: each record is
; copied from its RamWorks bank by xm_get_lc (language card), filtered, counted and
; turned into an entry (key u32 + index u16) in vb_ebuf; full buffers go to the
; list bank with xm_put.  Same result as the C loop of build_vlist for filespec *.*.
; Records: index i -> bank 1 + (i >> 10), address $0800 + ((i & 1023) << 5).
; Fields: name 0-15, dir 16, type 17, size 20-23, mdate 24-25, mtime 26-27, flags 29.
;   in:  vb_a, vb_b (records [a, b)), vb_d (directory, $FF = any), vb_cd (current
;        directory for its statistics), vb_sk (sort key 0-4), vb_max; vl_bank, vl_kb
;   in/out: vb_nv (entries), vb_tot (matching files), vb_cn, vb_cb (current dir)
        .export _vl_build
        .export _vb_a, _vb_b, _vb_d, _vb_cd, _vb_sk, _vb_max
        .export _vb_nv, _vb_tot, _vb_cn, _vb_cb
        .export _vl_rekey, _vr_s, _vr_n, _vr_off
        .export _vl_ties, _vt_n, _vt_off
        .export _vb_poll, _vb_abort

VB_EMAX = 42                    ; entries per buffer (252 bytes)
        .import _iobuf
vb_ebuf = _iobuf                ; entry buffer: atpg.c's iobuf, free while the list is built

        .bss
_vb_a:   .res 2
_vb_b:   .res 2
_vb_d:   .res 1
_vb_cd:  .res 1
_vb_sk:  .res 1
_vb_max: .res 2
_vb_nv:  .res 2
_vb_tot: .res 2
_vb_cn:  .res 2
_vb_cb:  .res 4
vb_cur:  .res 2                 ; record index
vb_bank: .res 1                 ; its bank / address
vb_addr: .res 2
vb_fa:   .res 2                 ; address in the list bank of the next flush
vb_eo:   .res 1                 ; bytes in vb_ebuf
vb_rec:  .res 30
vb_cc:   .res 6                 ; name characters coded 0-37
vb_t:    .res 2                 ; b3 accumulator and scratch
_vr_s:   .res 2                 ; vl_rekey: first entry, count, name offset
_vr_n:   .res 2
_vr_off: .res 1
vr_c:    .res 1                 ; entries in this chunk
vr_x:    .res 1
_vt_n:   .res 2                 ; vl_ties: entries [0, vt_n), first name offset
_vt_off: .res 1
vt_kb:   .res 2                 ; list base (vl_kb on entry)
vt_a:    .res 2                 ; current range [a, a + n), scan position i, run end j
vt_n:    .res 2
vt_i:    .res 2
vt_j:    .res 2
vt_o:    .res 1                 ; name offset of this level
vt_na:   .res 2                 ; the run: first entry, count
vt_nn:   .res 2
_vb_poll:  .res 1               ; 1: vl_build / vl_ties give up when a key waits (tree mode)
_vb_abort: .res 1               ; set when they gave up (the list is not valid)
vt_sp:   .res 1                 ; 6502 stack pointer on entry to vl_ties

        .segment "LC"           ; (main RAM is full; the LC is always mapped in for reading)
; C = 1 (and vb_abort = 1) when vb_poll is on and a key waits (keyboard, or the SSC in
; test mode); a keyboard key is NOT read, the main loop gets it; a test-mode byte is read
; (key_pend, or a screen dump answered at once).  ~30 cycles per call.
vb_chk:
        lda _vb_abort
        bne @yes
        lda _vb_poll
        beq @no
        lda KBD
        bmi @yes
        lda _test_mode
        beq @no
        lda SSCSTAT
        and #$08
        beq @no
        lda SSCDATA             ; test mode: the byte has to be read to be seen
        and #$7F
        cmp #$1E                ; screen dump request: answer it and go on building
        bne @key
        jsr dump
@no:    clc
        rts
@key:   ora #$80                ; any other key: kept for key_get / key_avail
        sta key_pend
@yes:   lda #1
        sta _vb_abort
        sec
        rts

        .code
vb_ia:                          ; record vb_cur -> vb_bank, vb_addr
        lda vb_cur+1            ; bank = 1 + (i >> 10)
        lsr a
        lsr a
        clc
        adc #1
        sta vb_bank
        lda vb_cur              ; addr = $0800 + ((i & $3FF) << 5)
        sta vb_addr
        lda vb_cur+1
        and #3
        sta vb_addr+1
        ldx #5
@sh:    asl vb_addr
        rol vb_addr+1
        dex
        bne @sh
        lda vb_addr+1
        clc
        adc #$08
        sta vb_addr+1
        rts

_vl_build:
        lda _vb_a
        sta vb_cur
        lda _vb_a+1
        sta vb_cur+1
        jsr vb_ia
        lda _vb_nv              ; fa = vl_kb + nv * 6
        asl a
        sta vb_t
        lda _vb_nv+1
        rol a
        sta vb_t+1              ; t = nv * 2
        lda vb_t
        asl a
        sta vb_fa
        lda vb_t+1
        rol a
        sta vb_fa+1             ; fa = nv * 4
        clc
        lda vb_fa
        adc vb_t
        sta vb_fa
        lda vb_fa+1
        adc vb_t+1
        sta vb_fa+1
        clc
        lda vb_fa
        adc _vl_kb
        sta vb_fa
        lda vb_fa+1
        adc _vl_kb+1
        sta vb_fa+1
        lda #0
        sta vb_eo

vb_loop:
        lda vb_cur              ; cur >= b: done
        cmp _vb_b
        lda vb_cur+1
        sbc _vb_b+1
        bcc @go
        jmp vb_flush
@go:    jsr vb_chk              ; a key waits: give up (tree mode)
        bcc @rd
        rts
@rd:    lda vb_addr             ; record -> vb_rec
        sta ptr1
        lda vb_addr+1
        sta ptr1+1
        lda #<vb_rec
        sta ptr2
        lda #>vb_rec
        sta ptr2+1
        ldy #30
        ldx vb_bank
        jsr xm_get_lc
        clc                     ; next record address
        lda vb_addr
        adc #32
        sta vb_addr
        bcc @f
        inc vb_addr+1
        lda vb_addr+1
        cmp #$88
        bne @f
        lda #$08
        sta vb_addr+1
        inc vb_bank
@f:     lda vb_rec+29           ; deleted?
        and #4
        bne vb_next
        lda _vb_d               ; other directory?
        cmp #$FF
        beq @dir
        cmp vb_rec+16
        bne vb_next
@dir:   lda vb_rec+16           ; statistics of the current directory
        cmp _vb_cd
        bne @tot
        inc _vb_cn
        bne @cb
        inc _vb_cn+1
@cb:    clc
        lda _vb_cb
        adc vb_rec+20
        sta _vb_cb
        lda _vb_cb+1
        adc vb_rec+21
        sta _vb_cb+1
        lda _vb_cb+2
        adc vb_rec+22
        sta _vb_cb+2
        lda _vb_cb+3
        adc vb_rec+23
        sta _vb_cb+3
@tot:   inc _vb_tot
        bne @max
        inc _vb_tot+1
@max:   lda _vb_nv              ; nv < max: one more entry
        cmp _vb_max
        lda _vb_nv+1
        sbc _vb_max+1
        bcs vb_next
        jsr vb_key
        inc _vb_nv
        bne @fl
        inc _vb_nv+1
@fl:    lda vb_eo
        cmp #VB_EMAX * 6
        bcc vb_next
        jsr vb_flush
vb_next:
        inc vb_cur
        bne @n
        inc vb_cur+1
@n:     jmp vb_loop

vb_flush:                       ; vb_ebuf -> list bank at vb_fa
        lda vb_eo
        beq @e
        sta _xm_len
        lda _vl_bank
        sta _xm_bank
        lda vb_fa
        sta _xm_addr
        lda vb_fa+1
        sta _xm_addr+1
        lda #<vb_ebuf
        sta _xm_ptr
        lda #>vb_ebuf
        sta _xm_ptr+1
        jsr _xm_put
        clc
        lda vb_fa
        adc vb_eo
        sta vb_fa
        bcc @z
        inc vb_fa+1
@z:     lda #0
        sta vb_eo
@e:     rts

; entry at vb_ebuf + vb_eo: key by vb_sk, index vb_cur; vb_eo += 6
vb_key:
        lda _vb_sk
        beq @name
        cmp #1
        beq @type
        cmp #2
        beq @date
        cmp #3
        beq @size
        lda vb_cur              ; 4: unsorted, key = index
        ldy vb_cur+1
        jsr vb_k01
        lda #0
        tay
        jmp vb_k23
@size:  lda vb_rec+20
        ldy vb_rec+21
        jsr vb_k01
        lda vb_rec+22
        ldy vb_rec+23
        jmp vb_k23
@date:  lda vb_rec+26
        ldy vb_rec+27
        jsr vb_k01
        lda vb_rec+24
        ldy vb_rec+25
        jmp vb_k23
@type:  jsr vb_codes
        ldx #0
        jsr vb_b3
        lda vb_t
        ldy vb_t+1
        jsr vb_k01
        lda vb_rec+17
        ldy #0
        jmp vb_k23
@name:  jsr vb_codes
        ldx #3
        jsr vb_b3
        lda vb_t
        ldy vb_t+1
        jsr vb_k01
        ldx #0
        jsr vb_b3
        lda vb_t
        ldy vb_t+1
        jmp vb_k23

vb_k01: ldx vb_eo               ; key bytes 0-1 = A/Y
        sta vb_ebuf,x
        tya
        sta vb_ebuf+1,x
        rts
vb_k23: ldx vb_eo               ; key bytes 2-3 = A/Y, index, eo += 6
        sta vb_ebuf+2,x
        tya
        sta vb_ebuf+3,x
        lda vb_cur
        sta vb_ebuf+4,x
        lda vb_cur+1
        sta vb_ebuf+5,x
        txa
        clc
        adc #6
        sta vb_eo
        rts

vb_codes:                       ; vb_cc[0..5] = first 6 name characters, coded
        ldx #0                  ; ('.' = 1, 0-9 = 2-11, A-Z/a-z = 12-37, end = 0)
vb_codesx:                      ; (from character X, which must not be past the end)
        ldy #0
@c:     lda vb_rec,x
        beq @st
        inx
        cmp #'.'
        bne @d
        lda #1
        bne @st
@d:     cmp #'9'+1
        bcs @l
        sec
        sbc #'0'-2
        bcs @st                 ; (always)
@l:     and #$DF
        sec
        sbc #'A'-12
@st:    sta vb_cc,y
        iny
        cpy #6
        bne @c
        rts

vb_b3:                          ; vb_t = cc[x] * 1444 + cc[x+1] * 38 + cc[x+2] (tables)
        ldy vb_cc,x
        lda vb_t1444l,y
        sta vb_t
        lda vb_t1444h,y
        sta vb_t+1
        ldy vb_cc+1,x
        clc
        lda vb_t
        adc vb_t38l,y
        sta vb_t
        lda vb_t+1
        adc vb_t38h,y
        sta vb_t+1
        clc
        lda vb_t
        adc vb_cc+2,x
        sta vb_t
        bcc @r
        inc vb_t+1
@r:     rts

        .rodata
vb_t1444l:
        .repeat 38, I
        .byte <(I * 1444)
        .endrep
vb_t1444h:
        .repeat 38, I
        .byte >(I * 1444)
        .endrep
vb_t38l:
        .repeat 38, I
        .byte <(I * 38)
        .endrep
vb_t38h:
        .repeat 38, I
        .byte >(I * 38)
        .endrep
        .code

; vl_rekey: entries [vr_s, vr_s + vr_n) of the list get as key the 6 name characters
; from position vr_off of their file (atpg.c vsort_range: runs of equal keys).
_vl_rekey:
@chunk: lda _vr_n               ; c = min(n, VB_EMAX)
        ldx _vr_n+1
        bne @big
        cmp #VB_EMAX
        bcc @c
        beq @c
@big:   lda #VB_EMAX
@c:     sta vr_c
        tax
        bne @go
        rts
@go:    lda #0                  ; Y = c * 6
@m6:    clc
        adc #6
        dex
        bne @m6
        sta vb_eo
        jsr vr_addr             ; chunk -> vb_ebuf
        lda #<vb_ebuf
        sta ptr2
        lda #>vb_ebuf
        sta ptr2+1
        ldy vb_eo
        ldx _vl_bank
        jsr xm_get_lc
        lda #0
        sta vr_x
@e:     ldx vr_x                ; record of the entry -> vb_rec (name only)
        lda vb_ebuf+4,x
        sta vb_cur
        lda vb_ebuf+5,x
        sta vb_cur+1
        jsr vb_ia
        lda vb_addr
        sta ptr1
        lda vb_addr+1
        sta ptr1+1
        lda #<vb_rec
        sta ptr2
        lda #>vb_rec
        sta ptr2+1
        ldy #16
        ldx vb_bank
        jsr xm_get_lc
        ldx #0                  ; skip vr_off characters (not past the end)
@sk:    cpx _vr_off
        beq @cd
        lda vb_rec,x
        beq @cd
        inx
        bne @sk
@cd:    jsr vb_codesx
        ldx #3
        jsr vb_b3
        ldx vr_x
        lda vb_t
        sta vb_ebuf,x
        lda vb_t+1
        sta vb_ebuf+1,x
        ldx #0
        jsr vb_b3
        ldx vr_x
        lda vb_t
        sta vb_ebuf+2,x
        lda vb_t+1
        sta vb_ebuf+3,x
        txa
        clc
        adc #6
        sta vr_x
        cmp vb_eo
        bcc @e
        jsr vr_addr             ; vb_ebuf -> chunk
        lda ptr1
        sta _xm_addr
        lda ptr1+1
        sta _xm_addr+1
        lda vb_eo
        sta _xm_len
        lda _vl_bank
        sta _xm_bank
        lda #<vb_ebuf
        sta _xm_ptr
        lda #>vb_ebuf
        sta _xm_ptr+1
        jsr _xm_put
        clc                     ; s += c, n -= c
        lda _vr_s
        adc vr_c
        sta _vr_s
        bcc @s
        inc _vr_s+1
@s:     sec
        lda _vr_n
        sbc vr_c
        sta _vr_n
        bcs @n
        dec _vr_n+1
@n:     jmp @chunk

vr_addr:                        ; ptr1 = vl_kb + vr_s * 6
        lda _vr_s
        asl a
        sta vb_t
        lda _vr_s+1
        rol a
        sta vb_t+1
        lda vb_t
        asl a
        sta ptr1
        lda vb_t+1
        rol a
        sta ptr1+1
        clc
        lda ptr1
        adc vb_t
        sta ptr1
        lda ptr1+1
        adc vb_t+1
        sta ptr1+1
        clc
        lda ptr1
        adc _vl_kb
        sta ptr1
        lda ptr1+1
        adc _vl_kb+1
        sta ptr1+1
        rts

; vl_ties: each run of equal keys of the sorted list [0, vt_n) gets the key of the next 6
; name characters (vl_rekey) and is sorted again (vl_sort), down to offset 12; same as the
; C vsort_range.  Recursion on the 6502 stack (7 bytes per level, at most 3 levels).
_vl_ties:
        tsx                     ; for vt_abt (it may leave from 3 levels down)
        stx vt_sp
        lda _vl_kb
        sta vt_kb
        lda _vl_kb+1
        sta vt_kb+1
        lda #0
        sta vt_a
        sta vt_a+1
        lda _vt_n
        sta vt_n
        lda _vt_n+1
        sta vt_n+1
        lda _vt_off
        sta vt_o
        jsr vt_level
vt_rest:
        lda vt_kb               ; restore vl_kb
        sta _vl_kb
        lda vt_kb+1
        sta _vl_kb+1
        rts
vt_abt: ldx vt_sp               ; a key waits: drop the recursion, restore vl_kb
        txs
        jmp vt_rest

vt_level:                       ; range vt_a / vt_n, offset vt_o
        lda #0
        sta vt_i
        sta vt_i+1
@loop:  jsr vb_chk
        bcs vt_abt
        jsr vt_base             ; i = dup(i)
        lda vt_i
        ldx vt_i+1
        jsr _vl_dup
        sta vt_i
        stx vt_i+1
        clc                     ; i + 1 >= n: done
        adc #1
        tay
        txa
        adc #0
        cmp vt_n+1
        bcc @run
        bne @done
        cpy vt_n
        bcc @run
@done:  rts
@run:   lda vt_i                ; j = end(i)
        ldx vt_i+1
        jsr _vl_end
        sta vt_j
        stx vt_j+1
        lda vt_kb               ; rekey [a + i, a + j) at offset o (absolute indexes)
        sta _vl_kb
        lda vt_kb+1
        sta _vl_kb+1
        clc
        lda vt_a
        adc vt_i
        sta vt_na
        sta _vr_s
        lda vt_a+1
        adc vt_i+1
        sta vt_na+1
        sta _vr_s+1
        sec
        lda vt_j
        sbc vt_i
        sta vt_nn
        sta _vr_n
        lda vt_j+1
        sbc vt_i+1
        sta vt_nn+1
        sta _vr_n+1
        lda vt_o
        sta _vr_off
        jsr _vl_rekey
        lda vt_j                ; this level resumes at j
        sta vt_i
        lda vt_j+1
        sta vt_i+1
        ldx #6                  ; save a, n, i, o; descend into the run
@push:  lda vt_a-1,x            ; (vt_a, vt_n, vt_i: 6 contiguous bytes)
        pha
        dex
        bne @push
        lda vt_o
        pha
        lda vt_na               ; new range = the run: sort it, then go deeper
        sta vt_a
        lda vt_na+1
        sta vt_a+1
        lda vt_nn
        sta vt_n
        lda vt_nn+1
        sta vt_n+1
        jsr vt_base
        jsr _vl_sort
        clc
        lda vt_o
        adc #6
        sta vt_o
        cmp #16
        bcs @up
        jsr vt_level
@up:    pla
        sta vt_o
        ldx #0
@pop:   pla
        sta vt_a,x
        inx
        cpx #6
        bne @pop
        jmp @loop

vt_base:                        ; vl_kb = vt_kb + 6 * vt_a, vl_n = vt_n
        lda vt_a
        asl a
        sta vb_t
        lda vt_a+1
        rol a
        sta vb_t+1
        lda vb_t
        asl a
        sta _vl_kb
        lda vb_t+1
        rol a
        sta _vl_kb+1
        clc
        lda _vl_kb
        adc vb_t
        sta _vl_kb
        lda _vl_kb+1
        adc vb_t+1
        sta _vl_kb+1
        clc
        lda _vl_kb
        adc vt_kb
        sta _vl_kb
        lda _vl_kb+1
        adc vt_kb+1
        sta _vl_kb+1
        lda vt_n
        sta _vl_n
        lda vt_n+1
        sta _vl_n+1
        rts
