; lgscan.inc - fast path of the volume log (2026-11-29).  Included by a2io.s.
; u8 lg_scan(void): from entry dent of the directory block in iobuf (plat_a2.c fs_readdir),
; every FILE entry becomes a record (struct file, 30 bytes: name 0-15, dir 16, type 17,
; aux 18-19, size 20-23, mdate 24-25, mtime 26-27, access 28, flags 29) written straight
; to its RamWorks bank (record nfiles: bank 1 + (nfiles >> 10), $0800 + ((nfiles & 1023) << 5));
; nfiles++, lg_done += blocks, lg_bytes += size.  Returns 1 after a DIRECTORY entry (it is
; entry dent - 1: C adds the directory) or 0 at the end of the block.  Full table:
; overflow |= 2 and the entry is skipped.  Only with a RamWorks (lg_fast).
; Measured before (C, 2026-11-29): add_file ~5 ms + fs_readdir ~1.9 ms per file.
        .export _lg_scan, _lg_dir, _lg_done, _lg_bytes
        .import _dent, _depb, _delen, _nfiles, _maxfiles, _overflow

        .bss
_lg_dir:   .res 1               ; directory being logged
_lg_done:  .res 4               ; blocks seen (progress bar)
_lg_bytes: .res 4               ; bytes of the files logged (volume statistics)
lg_rec:    .res 30

        .code
lg_map: .byte $10,17, $1F,18, $20,19, $15,20, $16,21, $17,22   ; entry offset, record offset
        .byte $21,24, $22,25, $23,26, $24,27, $1E,28
LG_NMAP = 11

_lg_scan:
        lda #<(_iobuf + 4)      ; ptr3 = entry dent
        sta ptr3
        lda #>(_iobuf + 4)
        sta ptr3+1
        ldx _dent
        beq @loop
@mul:   clc
        lda ptr3
        adc _delen
        sta ptr3
        bcc @m1
        inc ptr3+1
@m1:    dex
        bne @mul
        beq @loop               ; (always)
@next:  clc                     ; next entry (here: in reach of the branches below)
        lda ptr3
        adc _delen
        sta ptr3
        bcc @loop
        inc ptr3+1
@loop:  lda _dent
        cmp _depb
        bcc @ent
        lda #0                  ; end of the block
        tax
        rts
@ent:   inc _dent
        ldy #0
        lda (ptr3),y
        and #$F0
        beq @next               ; deleted entry
        ldy #$10
        lda (ptr3),y
        cmp #$0F
        bne @file
        lda #1                  ; directory: back to C
        ldx #0
        rts
@file:  lda _nfiles             ; table full?
        cmp _maxfiles
        lda _nfiles+1
        sbc _maxfiles+1
        bcc @room
        lda _overflow
        ora #2
        sta _overflow
        bne @next               ; (always)
@room:  ldy #0                  ; name (1-15 characters), zero filled to 16
        lda (ptr3),y
        and #$0F
        sta tmp1
        ldx #0
@nm:    cpx tmp1
        bcs @nz
        inx
        txa
        tay
        lda (ptr3),y
        sta lg_rec-1,x
        bne @nm                 ; (name characters are never 0)
@nz:    lda #0
@nzl:   sta lg_rec,x
        inx
        cpx #16
        bcc @nzl
        sta lg_rec+23           ; (A = 0) size byte 3, flags
        sta lg_rec+29
        lda _lg_dir
        sta lg_rec+16
        ldx #0
@mp:    ldy lg_map,x
        lda (ptr3),y
        ldy lg_map+1,x
        sta lg_rec,y
        inx
        inx
        cpx #LG_NMAP*2
        bcc @mp
        clc                     ; lg_done += blocks
        ldy #$13
        lda (ptr3),y
        adc _lg_done
        sta _lg_done
        iny
        lda (ptr3),y
        adc _lg_done+1
        sta _lg_done+1
        bcc @nb
        inc _lg_done+2
        bne @nb
        inc _lg_done+3
@nb:    clc                     ; lg_bytes += size
        lda lg_rec+20
        adc _lg_bytes
        sta _lg_bytes
        lda lg_rec+21
        adc _lg_bytes+1
        sta _lg_bytes+1
        lda lg_rec+22
        adc _lg_bytes+2
        sta _lg_bytes+2
        bcc @ns
        inc _lg_bytes+3
@ns:    lda _nfiles+1           ; record -> its bank
        lsr a
        lsr a
        clc
        adc #1
        sta _xm_bank
        lda _nfiles
        sta _xm_addr
        lda _nfiles+1
        and #3
        sta _xm_addr+1
        ldx #5
@sh:    asl _xm_addr
        rol _xm_addr+1
        dex
        bne @sh
        lda _xm_addr+1
        clc
        adc #$08
        sta _xm_addr+1
        lda #<lg_rec
        sta _xm_ptr
        lda #>lg_rec
        sta _xm_ptr+1
        lda #30
        sta _xm_len
        jsr _xm_put             ; (uses ptr1/ptr2, not ptr3)
        inc _nfiles
        bne @nn
        inc _nfiles+1
@nn:    jmp @next
