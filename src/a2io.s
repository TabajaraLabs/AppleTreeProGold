; AppleTree Pro Gold - Apple II low level I/O
; 80-column screen drivers (IIe aux-memory / Videx Videoterm), keyboard,
; ProDOS MLI call, printer output.  NMOS 6502 code (runs on II+).

        .export _scr_init, _scr_done, _scr_puts, _scr_fill
        .export _key_get, _key_avail
        .export _scr_inv, _key_oa, _scr_mach, _mli
        .export _prn_begin, _prn_char, _prn_end
        .export _test_mode, _scr_mtext
        .import popa
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

CSWL    = $36
CSWH    = $37
KBD     = $C000
KBDSTRB = $C010
OPNAPPL = $C061
COUT    = $FDED
HOME    = $FC58
VIDREG  = $C0B0         ; Videx in slot 3: CRTC address / bank select
VIDDAT  = $C0B1
SSCDATA = $C098         ; Super Serial Card in slot 1
SSCSTAT = $C099

        .data
_scr_inv:  .byte 0
_key_oa:   .byte 0
_scr_mach: .byte 0
_test_mode: .byte 0     ; 1 = keyboard also read from SSC slot 1 (test harness)
_scr_mtext: .byte 0     ; 1 = MouseText (enhanced IIe / IIc / IIgs)
gsav:      .byte 0
cx:        .byte 0
vbank4:    .byte 0
savcsw:    .word 0

        .rodata
baselo: .repeat 24, I
        .byte <($400 + (I .mod 8) * $80 + (I / 8) * $28)
        .endrep
basehi: .repeat 24, I
        .byte >($400 + (I .mod 8) * $80 + (I / 8) * $28)
        .endrep
m80lo:  .repeat 24, I
        .byte <(I * 80)
        .endrep
m80hi:  .repeat 24, I
        .byte >(I * 80)
        .endrep

; box glyphs (see plat.h G_*): screen code with MouseText, ASCII without
NGLYPH = 16
gmt:    .byte $A0, $DF, $4C, $5A, $5F, $53, $A0, $DF, $4C, $5A, $5F, $53, $5A, $5A, $54, $56
gasc:   .byte ' ', '-', '-', '|', '|', '-', '+', '+', '+', '+', '+', '+', '|', '+', '`', '.'

        .code

; ---------------------------------------------------------------- init
_scr_init:
        lda $BF98               ; ProDOS MACHID: %10xxxxxx = IIe/IIc/IIgs
        and #$C0
        cmp #$80
        bne @videx
        lda #0
        sta _scr_mach
        sta $C001               ; 80STORE on
        sta $C00D               ; 80COL on
        sta $C00F               ; ALTCHARSET on (lowercase + inverse lc)
        sta $C054               ; PAGE1
        sta $C051               ; TEXT on
        bit $C082               ; ROM: $FBC0 = $E0 enhanced IIe/IIgs, $00 IIc, $EA old IIe
        ldx $FBC0
        bit $C080               ; back to LC bank 2 (cc65 runtime)
        txa                     ; (BIT clobbered Z)
        beq @mt
        cmp #$E0
        bne @nomt
@mt:    lda #1
        sta _scr_mtext
@nomt:  lda $0303               ; serial test loader resident at $0300?
        cmp #'A'
        bne @nt
        lda $0304
        cmp #'T'
        bne @nt
        lda $0305
        cmp #'L'
        bne @nt
        lda #1
        sta _test_mode
@nt:    jmp clear
@videx: lda #1
        sta _scr_mach
        lda #$00                ; PR#3: let the card firmware initialise
        sta CSWL
        lda #$C3
        sta CSWH
        lda #$8C                ; form feed = clear screen
        jsr romcout
        lda #12                 ; CRTC start address = 0
        sta VIDREG
        lda #0
        sta VIDDAT
        lda #13
        sta VIDREG
        lda #0
        sta VIDDAT
        lda #10                 ; cursor off
        sta VIDREG
        lda #$20
        sta VIDDAT
        jmp clear

_scr_done:
        lda _scr_mach
        bne @v
        sta $C000               ; 80STORE off
        sta $C00C               ; 80COL off
        sta $C00E               ; ALTCHARSET off
        bit $C082               ; ROM
        jsr HOME
        bit $C080               ; back to LC bank 2 (cc65 runtime)
        rts
@v:     lda #$8C
romcout:
        bit $C082
        jsr COUT
        bit $C080
        rts

clear:  lda #0
        sta tmp2
@lp:    ldx #0
        ldy tmp2
        jsr setpos
        ldx #80
@c:     lda #' '
        jsr conv
        jsr put
        dex
        bne @c
        inc tmp2
        lda tmp2
        cmp #24
        bne @lp
        lda #0
        tax
        rts

; ---------------------------------------------------------------- position
; X = column, Y = row
setpos: stx cx
        lda _scr_mach
        bne @v
        lda baselo,y
        sta ptr1
        lda basehi,y
        sta ptr1+1
        rts
@v:     lda $CFFF               ; release C800 space
        lda $C300               ; select slot 3 C800 space (Videx RAM at $CC00)
        txa
        clc
        adc m80lo,y
        sta tmp3
        lda m80hi,y
        adc #0
        sta tmp4
        lda tmp3
        sta ptr1
        lda tmp4
        and #1
        ora #$CC
        sta ptr1+1
        lda tmp4
        lsr a
        asl a
        asl a
        sta vbank4
        rts

; A = ascii -> A = screen code (uses X? no: preserves X,Y)
conv:   and #$7F
        cmp #$20
        bcs @p
        cmp #NGLYPH
        bcs @sp
        sty gsav                ; box glyph 1..NGLYPH-1
        tay
        lda _scr_mtext
        beq @asc
        lda gmt,y               ; ready-made screen code (MouseText / normal)
        ldy gsav
        rts
@asc:   lda gasc,y
        ldy gsav
        jmp conv
@sp:    lda #$20
@p:     pha
        lda _scr_mach
        bne @vid
        lda _scr_inv
        bne @inv
        pla
        ora #$80
        rts
@inv:   pla
        cmp #$40
        bcc @r
        cmp #$60
        bcs @r
        and #$3F
@r:     rts
@vid:   lda _scr_inv
        beq @vn
        pla
        ora #$80
        rts
@vn:    pla
        rts

; store screen code A at cursor, advance (preserves X)
put:    sta tmp1
        lda _scr_mach
        bne @v
        lda cx
        lsr a
        tay
        lda tmp1
        bcs @main
        sta $C055               ; PAGE2 -> aux text memory (even columns)
        sta (ptr1),y
        sta $C054
        inc cx
        rts
@main:  sta (ptr1),y
        inc cx
        rts
@v:     txa
        pha
        ldx vbank4
        lda VIDREG,x            ; select 512-byte bank
        ldy #0
        lda tmp1
        sta (ptr1),y
        inc ptr1
        bne @ok
        inc ptr1+1
        lda ptr1+1
        cmp #$CE
        bne @ok
        lda #$CC
        sta ptr1+1
        lda vbank4
        clc
        adc #4
        sta vbank4
@ok:    inc cx
        pla
        tax
        rts

; void __fastcall__ scr_puts(u8 x, u8 y, const char *s)
_scr_puts:
        sta ptr2
        stx ptr2+1
        jsr popa
        pha
        jsr popa
        tax
        pla
        tay
        jsr setpos
@lp:    lda cx
        cmp #80
        bcs @done
        ldy #0
        lda (ptr2),y
        beq @done
        jsr conv
        jsr put
        inc ptr2
        bne @lp
        inc ptr2+1
        jmp @lp
@done:  rts

; void __fastcall__ scr_fill(u8 x, u8 y, u8 n, u8 c)
_scr_fill:
        sta tmp2                ; char
        jsr popa
        sta ptr2                ; count
        jsr popa
        pha
        jsr popa
        tax
        pla
        tay
        jsr setpos
@lp:    lda ptr2
        beq @done
        lda cx
        cmp #80
        bcs @done
        lda tmp2
        jsr conv
        jsr put
        dec ptr2
        jmp @lp
@done:  rts

; ---------------------------------------------------------------- test mode: Ctrl-Reset
; cc65's crt0 points the RESET vector at exit (ProDOS QUIT -> Bitsy Bye).  With the serial
; loader v2 resident ("AT" at $0303, JMP at $0308) a constructor points it at the loader's
; command entry instead, so Ctrl-Reset (or a reset from the PC) lands in the loader.
; In ONCE: runs once after crt0 sets the vector, and its bytes become BSS afterwards (free).
        .import reset
        .constructor tm_reset
        .segment "ONCE"
tm_reset:
        lda $0303
        cmp #'A'
        bne @r
        lda $0304
        cmp #'T'
        bne @r
        lda $0308
        cmp #$4C                ; loader v2: JMP cmdent at $0308 (v1 has no such entry)
        bne @r
        ldx #$08                ; crt0 reset: X = low, A = high; sets SOFTEV and PWREDUP
        lda #$03
        jmp reset
@r:     rts
        .code

; ---------------------------------------------------------------- help text -> RamWorks bank 1
; The help text (atpg.c helptxt, segment HELP, see atpg.cfg) is loaded after the LC image, in what
; becomes BSS.  This constructor runs before crt0 clears the BSS and before crt0 copies the LC: it
; copies the LC itself (same as crt0, which copies it again later) so it can call xm_init, then
; puts the text in bank 1 at $8800 (above the file records, $0800-$87FF).  It must not write
; any BSS variable: the BSS overlays ONCE and the LC image at this point.
        .import __HELP_LOAD__, __HELP_SIZE__, __ONCE_LOAD__, __ONCE_SIZE__
        .import __LC_LAST__, __LC_START__, bltu2
        .constructor help_stash
        .segment "ONCE"
help_stash:
        bit $C081                       ; LC bank 2: read ROM, write RAM
        bit $C081
        lda #<(__ONCE_LOAD__ + __ONCE_SIZE__)
        ldy #>(__ONCE_LOAD__ + __ONCE_SIZE__)
        sta $9B
        sty $9C
        lda #<((__ONCE_LOAD__ + __ONCE_SIZE__) + (__LC_LAST__ - __LC_START__))
        ldy #>((__ONCE_LOAD__ + __ONCE_SIZE__) + (__LC_LAST__ - __LC_START__))
        sta $96
        sty $97
        lda #<__LC_LAST__
        ldy #>__LC_LAST__
        sta $94
        sty $95
        jsr bltu2                       ; Applesoft block move (ROM)
        bit $C080                       ; LC bank 2: read RAM
        jsr _xm_init                    ; (uses only zero page and the soft switches)
        cmp #0
        beq @r                          ; no RamWorks: help() shows one line
        lda #<__HELP_LOAD__             ; NOT xm_put: its variables are in the BSS, which
        sta ptr1                        ; overlays this code and the LC image (crt0 copies the
        lda #>__HELP_LOAD__             ; LC again after the constructors) - zero page only
        sta ptr1+1
        lda #$00
        sta ptr2
        lda #$88
        sta ptr2+1
        php
        sei
        lda #1
        sta XMBANK
        sta RAMWRON                     ; writes -> aux bank 1 (code and source stay in main)
        ldx #>(__HELP_SIZE__ + 255)     ; pages
        ldy #0
@l:     lda (ptr1),y
        sta (ptr2),y
        iny
        bne @l
        inc ptr1+1
        inc ptr2+1
        dex
        bne @l
        sta RAMWROFF
        lda #0
        sta XMBANK
        plp
@r:     rts
        .code

; ---------------------------------------------------------------- keyboard
_key_get:
        lda key_pend            ; test-mode byte read by vb_chk (vlbuild.inc)?
        beq @w
        and #$7F
        ldx #0
        stx key_pend
        beq @sk                 ; (always)
@w:     lda KBD
        bmi @kbd
        lda _test_mode
        beq @w
        lda SSCSTAT
        and #$08                ; receive register full?
        beq @w
        lda SSCDATA
        and #$7F
@sk:    cmp #$1C                ; ^\ = back to the serial loader v2, command entry $0308 (test
        bne @nl                 ;      mode only: it is resident, test_mode was set by its signature;
        bit $C082               ;      loader v1 has no $0308 entry: needs tools/loader_v2).
        jmp $0308               ;      ROM in: the next program's crt0 calls the Monitor ROM
@nl:    cmp #$1E                ; ^^ = send screen dump to the test host
        bne @nd
        jsr dump
        jmp @w
@nd:    cmp #$1D                ; ^] = Open-Apple prefix from the test host
        bne @ser
        lda #$80
        sta _key_oa
@w2:    lda SSCSTAT
        and #$08
        beq @w2
        lda SSCDATA
        and #$7F
        ldx #0
        rts
@ser:   ldx #0
        stx _key_oa
        rts
@kbd:   sta KBDSTRB
        and #$7F
        pha
        lda #0
        sta _key_oa
        lda _scr_mach
        bne @r
        lda OPNAPPL
        and #$80
        sta _key_oa
@r:     pla
        ldx #0
        rts

        .segment "LC"           ; (main RAM is full)
_key_avail:
        lda key_pend
        bne @r
        lda KBD
        and #$80
        bne @r
        lda _test_mode
        beq @r
        lda SSCSTAT
        and #$08
@r:     ldx #0
        rts
        .bss
key_pend: .res 1                ; test-mode key read early by vb_chk (bit 7 set), 0 = none
        .code

; send 'S' + 1024 bytes of main text page + 1024 bytes of aux text page
dump:   lda #'S'
        jsr sendb
        jsr dpage
        sta $C055
        jsr dpage
        sta $C054
        rts
dpage:  lda #$00
        sta ptr1
        lda #$04
        sta ptr1+1
        ldy #0
@l:     lda (ptr1),y
        jsr sendb
        iny
        bne @l
        inc ptr1+1
        lda ptr1+1
        cmp #$08
        bne @l
        rts
sendb:  pha
@w:     lda SSCSTAT
        and #$10
        beq @w
        pla
        sta SSCDATA
        rts

; ---------------------------------------------------------------- ProDOS
; u8 __fastcall__ mli(u8 cmd, void *parms)
_mli:   sta mparm
        stx mparm+1
        jsr popa
        sta mcmd
        jsr $BF00
mcmd:   .byte 0
mparm:  .word 0
        ldx #0
        rts

; ---------------------------------------------------------------- printer
_prn_begin:
        lda CSWL
        sta savcsw
        lda CSWH
        sta savcsw+1
        lda #0
        sta CSWL
        lda #$C1
        sta CSWH
        rts
_prn_char:
        ora #$80
        jmp romcout
_prn_end:
        lda savcsw
        sta CSWL
        lda savcsw+1
        sta CSWH
        rts

; ---------------------------------------------------------------- I/O buffers
; Replace cc65's heap based ProDOS buffers with 2 fixed 1K buffers at
; $1800 and $1C00 (directory tree lives at $0800-$13FF, tables at $1400).
        .export iobuf_alloc, iobuf_free
        .import popax
        .bss
bufmap: .res 1
        .code
iobuf_alloc:                    ; posix_memalign(void **p, size_t align, size_t size)
        jsr popax               ; alignment (ignored)
        jsr popax               ; memptr
        sta ptr1
        stx ptr1+1
        ldx #0
        lda #1
@f:     bit bufmap
        beq @got
        asl a
        inx
        cpx #2
        bne @f
        lda #2                  ; ENOMEM
        ldx #0
        rts
@got:   ora bufmap
        sta bufmap
        txa
        asl a
        asl a
        clc
        adc #$18
        ldy #1
        sta (ptr1),y
        dey
        lda #0
        sta (ptr1),y
        tax
        rts
iobuf_free:                     ; A/X = pointer
        txa
        sec
        sbc #$18
        lsr a
        lsr a
        tax
        lda #1
@s:     dex
        bmi @c
        asl a
        jmp @s
@c:     eor #$FF
        and bufmap
        sta bufmap
        rts

; ---------------------------------------------------------------- RamWorks (etapa 1, 2026-11-28)
; Expansion memory on the IIe: RamWorks-style bank register at $C073 selects
; which 64K aux bank RAMRD/RAMWRT (and ALTZP) reach.  Bank 0 = standard aux
; (/RAM and the 80-column text page) and is never used for data.
; While RAMRD is on, EVERY read of $0200-$BFFF (opcodes included) comes from aux,
; so the reading code lives in the language card (segment LC, $D400+), which
; RAMRD does not affect (ALTZP stays off: zero page and stack stay in main).
; Parameters are copied to zero page before RAMRD is switched on (the C
; variables are in main RAM and would be unreadable).
        .export _xm_init, _xm_get, _xm_put
        .export _xm_bank, _xm_len, _xm_addr, _xm_ptr
RAMRDOFF = $C002
RAMRDON  = $C003
RAMWROFF = $C004
RAMWRON  = $C005
XMBANK   = $C073
XMTEST   = $0800                ; probe byte used by xm_init (restored in bank 0)

        .bss
_xm_bank: .res 1                ; aux bank
_xm_len:  .res 1                ; bytes to copy (1..255)
_xm_addr: .res 2                ; address in the aux bank ($0800-$BFFF)
_xm_ptr:  .res 2                ; buffer in main RAM (not $0400-$07FF)

        .code
xm_args:                        ; ptr1 = aux address, ptr2 = main buffer, Y = len, X = bank
        lda _xm_addr
        sta ptr1
        lda _xm_addr+1
        sta ptr1+1
        lda _xm_ptr
        sta ptr2
        lda _xm_ptr+1
        sta ptr2+1
        ldy _xm_len
        ldx _xm_bank
        rts

_xm_put:                        ; main xm_ptr -> aux bank xm_bank : xm_addr
        jsr xm_args             ; (RAMWRT only redirects writes: can run from main RAM)
        php
        sei
        stx XMBANK
        sta RAMWRON
@l:     dey
        lda (ptr2),y
        sta (ptr1),y
        cpy #0
        bne @l
        sta RAMWROFF
        lda #0
        sta XMBANK
        plp
        rts

_xm_get:                        ; aux bank xm_bank : xm_addr -> main xm_ptr
        jsr xm_args
        jmp xm_get_lc

        .segment "LC"
xm_get_lc:
        php
        sei
        stx XMBANK
        sta RAMRDON
@l:     dey
        lda (ptr1),y            ; aux
        sta (ptr2),y            ; main (RAMWRT off)
        cpy #0
        bne @l
        sta RAMRDOFF
        lda #0
        sta XMBANK
        plp
        rts

; u8 xm_init(void): number of usable banks above bank 0 (0 = no RamWorks).
; Writes the bank number into XMTEST of banks 127..0 (descending, so a bank that
; mirrors a lower one is overwritten by it), then reads back from bank 1 up and
; stops at the first bank that does not hold its own number.  Bank 0's byte is
; saved and restored.  Assumes contiguous bank numbers.
_xm_init:
        php
        sei
        lda #0
        sta XMBANK
        sta RAMRDON
        lda XMTEST              ; bank 0 byte (aux)
        sta tmp1                ; zero page = main (ALTZP off)
        sta RAMWRON
        ldx #127
@w:     stx XMBANK
        stx XMTEST
        dex
        bpl @w
        ldx #1
@r:     stx XMBANK
        cpx XMTEST
        bne @e
        inx
        bpl @r
@e:     dex                     ; X = last good bank = number of extra banks
        lda #0
        sta XMBANK
        lda tmp1
        sta XMTEST              ; restore bank 0 (RAMWRT still on)
        sta RAMWROFF
        sta RAMRDOFF
        plp
        txa
        ldx #0
        rts
        .code

; ---------------------------------------------------------------- visible list (2026-11-29)
; The list of files shown (atpg.c) lives in a RamWorks bank: entries of 6 bytes
; (key u32 + file index u16) from vl_kb.  Its sort runs inside that bank: vl_init copies the
; code of vlsort.inc to VLCODE of bank vl_bank; vl_sort / vl_dup select the bank,
; switch RAMWRT on, store their parameters in the bank's variables (VLVARS), then
; jump to the language card, switch RAMRD on and call the code in the bank.
        .export _vl_init, _vl_sort, _vl_dup, _vl_end
        .export _vl_bank, _vl_kb, _vl_n
        .importzp ptr3
VLCODE = $BC00
VLVARS = $BF00
VN   = VLVARS+0                 ; entries
VKB  = VLVARS+2                 ; first entry
VS   = VLVARS+4                 ; vl_dup start / scan position
G6   = VLVARS+6                 ; gap * 6
LIM  = VLVARS+8                 ; address of entry gap
IP   = VLVARS+10                ; address of entry i
GI   = VLVARS+12                ; gap number
T    = VLVARS+13                ; entry being inserted (6)
CNT  = VLVARS+19                ; loop counter (2)

        .bss
_vl_bank: .res 1                ; 0 = no RamWorks (atpg.c keeps the list in main RAM)
_vl_kb:   .res 2
_vl_n:    .res 2

        .rodata
        .include "vlsort.inc"
        .assert vl_image_size <= $0300, error, "vlsort: over $BC00-$BEFF"
        .out .sprintf("vlsort: %d bytes", vl_image_size)

        .code
_vl_init:                       ; copy the code into bank vl_bank, 256 bytes per xm_put
        lda #<vl_image
        sta _xm_ptr
        lda #>vl_image
        sta _xm_ptr+1
        lda #<VLCODE
        sta _xm_addr
        lda #>VLCODE
        sta _xm_addr+1
        lda _vl_bank
        sta _xm_bank
        lda #0                  ; 0 = 256 bytes
        sta _xm_len
        lda #>(vl_image_size + 255)
        sta tmp1                ; pages (whole pages: a few bytes past the end are copied too)
@pg:    jsr _xm_put
        inc _xm_ptr+1
        inc _xm_addr+1
        dec tmp1
        bne @pg
        rts

vl_args:                        ; (SEI done) bank on, RAMWRT on, parameters -> bank
        ldy _vl_bank
        sty XMBANK
        sta RAMWRON
        ldy _vl_n
        sty VN
        ldy _vl_n+1
        sty VN+1
        ldy _vl_kb
        sty VKB
        ldy _vl_kb+1
        sty VKB+1
        rts

_vl_sort:
        php
        sei
        jsr vl_args
        jmp vl_lcsort

_vl_dup:                        ; u16 vl_dup(u16 start)
        php
        sei
        jsr vl_args
        sta VS
        stx VS+1
        jmp vl_lcdup

_vl_end:                        ; u16 vl_end(u16 start)
        php
        sei
        jsr vl_args
        sta VS
        stx VS+1
        jmp vl_lcend

        .segment "LC"
vl_lcsort:
        sta RAMRDON
        jsr VLCODE
        jmp vl_lcout
vl_lcend:
        sta RAMRDON
        jsr VLCODE+6
        jmp vl_lcout
vl_lcdup:
        sta RAMRDON
        jsr VLCODE+3
vl_lcout:
        sta RAMRDOFF            ; A/X (vl_dup result) are kept
        sta RAMWROFF
        ldy #0
        sty XMBANK
        plp
        rts
        .code
        .include "vlbuild.inc"
        .include "lgscan.inc"

