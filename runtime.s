; Code added to Wizards & Warriors for the tall view.

; ---- vertical NES core registers
VIEW_CTRL   = $4100
VIEW_TOP    = $4105         ; extra lines above the game's own picture
VIEW_BOTTOM = $4106         ; extra lines below it
STATUS_MODE = $4107
STATUS_LINE = $4108         ; first line of the game's status bar
STATUS_H    = $4109
BLANK_COLOR = $410A
FREE_TIME   = $410E
BAND_SELECT = $4110         ; 0 above, 1 below
BAND_COLUMN = $4111
BAND_ROW    = $4112
BAND_TILE   = $4113         ; also moves to the next column
BAND_COLORS = $4114
BAND_FINE_X = $4115
BAND_FINE_Y = $4116
SPR_CLEAR   = $4120
SPR_X       = $4121
SPR_Y       = $4122
SPR_Y_HI    = $4123
SPR_TILE    = $4124
SPR_ATTR    = $4125         ; also adds the sprite

VIEW_ON     = $0F           ; tall view, extra sprites, no flicker, extra background
BANK_SWITCH = $8000

; ---- the game's memory
g_bank      = $00           ; bits 3-4 choose the name table, the rest the bank
g_map_add   = $1E           ; added to block pointers
g_tile_add  = $20           ; added to tile pointers
g_block_lo  = $22           ; low bytes of a screen's block list
g_block_hi  = $24
g_strip     = $40           ; one palette number per 16 lines
g_level_h   = $3F
g_split     = $36
g_cam_x     = $49
g_cam_y     = $4B
g_mode      = $6F           ; how the room's colors are laid out
g_screens   = $9D
g_screenrow = $05C6
g_room      = $065D

; ---- scratch, saved and put back
ptr         = $F0
wx          = $F2           ; place in the level
wy          = $F4
band        = $F6
row         = $F7
rows        = $F8
column      = $F9
pad_top     = $FA
pad_bottom  = $FB
tmp         = $FC
level_h     = $FD           ; height of the room in screens of 256 lines
SCRATCH     = 14

; ---- helpers in RAM. The game uses nothing from $06B3 on.
ram_exit    = $06C0
ram_read2   = $06CC

PLAY_H      = 185           ; lines of the game's own picture above the status bar
EXTRA       = 107           ; lines added in all

        .bank 4
        .org $8000
        LDX #exit_end-exit_code-1
copy_exit:
        LDA exit_code,X
        STA ram_exit,X
        DEX
        BPL copy_exit

        ; Only while playing: the camera is set and the level pointers are in place
        LDA g_cam_x
        ORA g_cam_x+1
        ORA g_cam_y
        ORA g_cam_y+1
        BEQ view_off
        LDA g_screens+1
        CMP #$80
        BCC view_off
        LDA g_block_lo+1
        CMP #$80
        BCC view_off
        LDA g_block_hi+1
        CMP #$80
        BCC view_off
        BCS playing
view_off:
        LDA #0
        STA VIEW_CTRL
        JMP ram_exit

playing:
        LDX #0
save:   LDA ptr,X
        PHA
        INX
        CPX #SCRATCH
        BNE save
        LDA #1
        STA FREE_TIME
        LDX #read2_end-read2_code-1
copy_read2:
        LDA read2_code,X
        STA ram_read2,X
        DEX
        BPL copy_read2

        ; Room height: second byte of the room's description
        LDA g_room
        TAY
        LDA #<$8892
        STA ptr
        LDA #>$8892
        STA ptr+1
        JSR ram_read2
        STA tmp
        LDA #<$88C1
        STA ptr
        LDA #>$88C1
        STA ptr+1
        JSR ram_read2
        STA ptr+1
        LDA tmp
        STA ptr
        LDY #1
        JSR ram_read2
        CLC
        ADC #1
        STA level_h

        ; Normally 52 lines above and 55 below; near the edges of the level the
        ; picture shifts instead of showing what is outside
        LDA #52
        STA pad_top
        LDA #55
        STA pad_bottom
        LDA level_h
        CMP #2
        BCS two_or_more
        LDA g_cam_y
        CMP #EXTRA
        BCC one_ok
        LDA #EXTRA
one_ok: STA pad_top
        LDA #EXTRA
        SEC
        SBC pad_top
        STA pad_bottom
        BEQ one_end
one_end:
        JMP pads_done
two_or_more:
        LDA g_cam_y+1
        BNE not_top
        LDA g_cam_y
        CMP #52
        BCS not_top
        STA pad_top
        LDA #EXTRA
        SEC
        SBC pad_top
        STA pad_bottom
        JMP pads_done
not_top:
        LDA g_cam_y
        CLC
        ADC #PLAY_H+55
        STA tmp
        LDA g_cam_y+1
        ADC #0
        SEC
        SBC level_h
        BCC pads_done
        LDA tmp
        CMP #55
        BCC over_ok
        LDA #55
over_ok:
        STA tmp
        LDA #55
        SEC
        SBC tmp
        STA pad_bottom
        LDA #EXTRA
        SEC
        SBC pad_bottom
        STA pad_top
pads_done:
        LDA pad_top
        STA VIEW_TOP
        LDA pad_bottom
        STA VIEW_BOTTOM
        LDA #1
        STA STATUS_MODE
        LDA #PLAY_H
        STA STATUS_LINE
        LDA #52
        STA STATUS_H
        LDA #$0F
        STA BLANK_COLOR
        LDA #VIEW_ON
        STA VIEW_CTRL
        LDA #0
        STA SPR_CLEAR

        ; ---- the level above and below
        LDA #0
        STA band
next_band:
        LDA band
        STA BAND_SELECT
        LDA g_cam_x
        AND #7
        STA BAND_FINE_X
        LDA band
        BNE band_below
        LDA g_cam_y
        SEC
        SBC pad_top
        STA wy
        LDA g_cam_y+1
        SBC #0
        STA wy+1
        LDA pad_top
        BNE above_used
        JMP band_done
above_used:
        LSR
        LSR
        LSR
        CLC
        ADC #2
        STA rows
        JMP band_start
band_below:
        LDA g_cam_y
        CLC
        ADC #PLAY_H
        STA wy
        LDA g_cam_y+1
        ADC #0
        STA wy+1
        LDA pad_bottom
        BNE below_used
        JMP bands_done
below_used:
        LSR
        LSR
        LSR
        CLC
        ADC #2
        STA rows
band_start:
        LDA wy
        AND #7
        STA BAND_FINE_Y
        LDA wy
        AND #$F8
        STA wy
        LDA rows
        CMP #14
        BCC rows_ok
        LDA #14
        STA rows
rows_ok:
        LDA #0
        STA row
next_row:
        LDA #0
        STA BAND_COLUMN
        LDA row
        STA BAND_ROW
        LDA g_cam_x
        STA wx
        LDA g_cam_x+1
        STA wx+1
        LDA #0
        STA column
next_column:
        LDA wy+1
        BMI outside
        CMP level_h
        BCS outside
        JSR level_tile
        PHA
        JSR level_colors
        STA BAND_COLORS
        PLA
        STA BAND_TILE
        JMP column_done
outside:
        LDA #0
        STA BAND_COLORS
        STA BAND_TILE
column_done:
        LDA wx
        CLC
        ADC #8
        STA wx
        LDA wx+1
        ADC #0
        STA wx+1
        INC column
        LDA column
        CMP #32
        BEQ row_done
        JMP next_column
row_done:
        LDA wy
        CLC
        ADC #8
        STA wy
        LDA wy+1
        ADC #0
        STA wy+1
        INC row
        LDA row
        CMP rows
        BEQ band_done
        JMP next_row
band_done:
        INC band
        LDA band
        CMP #2
        BEQ bands_done
        JMP next_band
bands_done:
        LDA #0
        STA FREE_TIME
        LDX #SCRATCH-1
restore:
        PLA
        STA ptr,X
        DEX
        BPL restore
        JMP ram_exit

; ---- tile at wx, wy: screen, 64-dot block, 32-dot block, 8-dot tile
level_tile:
        LDX wy+1
        LDA g_screenrow,X
        CLC
        ADC wx+1
        TAY
        LDA g_screens
        STA ptr
        LDA g_screens+1
        STA ptr+1
        JSR ram_read2
        TAY
        LDA g_block_lo
        STA ptr
        LDA g_block_lo+1
        STA ptr+1
        JSR ram_read2
        PHA
        LDA g_block_hi
        STA ptr
        LDA g_block_hi+1
        STA ptr+1
        JSR ram_read2
        STA ptr+1
        PLA
        STA ptr
        LDA ptr+1
        CMP #$80
        BCS screen_ok
        LDA #0
        RTS
screen_ok:
        LDA wy
        AND #$C0
        LSR
        LSR
        LSR
        LSR
        PHA
        LDA wx
        LSR
        LSR
        LSR
        LSR
        LSR
        LSR
        STA tmp
        PLA
        ORA tmp
        TAY
        JSR ram_read2
        TAY
        LDA #<$AAA9
        STA ptr
        LDA #>$AAA9
        STA ptr+1
        JSR ram_read2
        PHA
        LDA #<$ABA9
        STA ptr
        LDA #>$ABA9
        STA ptr+1
        JSR ram_read2
        STA ptr+1
        PLA
        CLC
        ADC g_map_add
        STA ptr
        LDA ptr+1
        ADC g_map_add+1
        STA ptr+1
        CMP #$80
        BCC no_tile
        LDA wy
        AND #$20
        LSR
        LSR
        LSR
        LSR
        PHA
        LDA wx
        AND #$20
        LSR
        LSR
        LSR
        LSR
        LSR
        STA tmp
        PLA
        ORA tmp
        TAY
        JSR ram_read2
        TAY
        LDA #<$8F69
        STA ptr
        LDA #>$8F69
        STA ptr+1
        JSR ram_read2
        PHA
        LDA #<$9011
        STA ptr
        LDA #>$9011
        STA ptr+1
        JSR ram_read2
        STA ptr+1
        PLA
        CLC
        ADC g_tile_add
        STA ptr
        LDA ptr+1
        ADC g_tile_add+1
        STA ptr+1
        CMP #$80
        BCC no_tile
        LDA wy
        AND #$18
        LSR
        PHA
        LDA wx
        AND #$18
        LSR
        LSR
        LSR
        STA tmp
        PLA
        ORA tmp
        TAY
        JSR ram_read2
        RTS
no_tile:
        LDA #0
        RTS

; ---- palette number at wx, wy, worked out as the game does ($811E in bank 2).
; The room is cut into colored strips by height; most modes have one line where the
; colors change. Y ends up as the colors of the outer 32 dots, tmp as those between.
level_colors:
        LDA wy                  ; X = height in units of 16 lines
        LSR
        LSR
        LSR
        LSR
        PHA
        LDA wy+1
        ASL
        ASL
        ASL
        ASL
        STA tmp
        PLA
        ORA tmp
        TAX

        LDA g_mode
        BEQ strip_table
        CMP #4
        BNE not_mode4
        LDA g_room
        CMP #$17
        BEQ room17
strip_table:
        TXA
        CMP #$10
        BCC first_strip
        SEC
        SBC #$10
        TAY
        LDA g_strip
        STA ptr
        LDA g_strip+1
        STA ptr+1
        CMP #$80
        BCC no_strips
        JSR ram_read2
        AND #3
        RTS
first_strip:
        LDA #0
        RTS
no_strips:
        LDA g_mode
        CMP #4
        BNE strip_zero
        LDA #2
        RTS
strip_zero:
        LDA #0
        RTS

room17: TXA
        AND #$FE
        CMP #$57
        BCC r17_above
        BEQ r17_line
        LDA #$FF
        JMP r17_set
r17_above:
        LDA #$AA
        JMP r17_set
r17_line:
        LDA #$FA
r17_set:
        TAY
        STA tmp
        JMP pick

not_mode4:
        LDA g_mode
        CMP #5
        BEQ mode5
        CMP #1
        BEQ mode1
        CMP #2
        BEQ mode2
        LDA #3
        RTS

mode5:  TXA
        AND #$FE
        CMP #$BD
        BCC m5_above
        LDA #$FA
        JMP m5_set
m5_above:
        LDA #$55
m5_set: TAY
        STA tmp
        JMP pick

mode1:  LDA g_level_h
        AND #$0F
        ASL
        ASL
        ASL
        ASL
        ORA #$0D
        STA tmp
        LDY #0
        TXA
        AND #$FE
        CMP tmp
        BCC m1_above
        BEQ m1_line
        LDA #0
        JMP m1_set
m1_above:
        LDA #$55
        JMP m1_set
m1_line:
        LDA #5
m1_set: STA tmp
        JMP pick

mode2:  LDA g_room
        CMP #$26
        BEQ m2_room26
        LDA wy+1
        AND #$F0
        BNE m2_deep
        TXA
        AND #$FE
        CMP g_split
        BCC m2_above
        BEQ m2_line
        LDY #$AA
        LDA #$FF
        JMP m2_set
m2_above:
        LDY #0
        LDA #$55
        JMP m2_set
m2_line:
        LDY #$A0
        LDA #$F5
        JMP m2_set
m2_room26:
        LDA #$AD
        JMP m2_limit
m2_deep:
        LDA #$0D
m2_limit:
        STA tmp
        LDY #$AA
        TXA
        AND #$FE
        CMP tmp
        BCC m2_low
        BEQ m2_at
        LDA #$AA
        JMP m2_set
m2_low: LDA #$FF
        JMP m2_set
m2_at:  LDA #$AF
m2_set: STA tmp

pick:   LDA wx
        LSR
        LSR
        LSR
        LSR
        LSR
        AND #7
        BEQ outer
        CMP #7
        BEQ outer
        LDA tmp
        BNE have_colors
        JMP have_colors
outer:  TYA
have_colors:
        STA tmp
        LDA wy
        AND #$10
        BEQ upper_half
        LDA tmp
        LSR
        LSR
        LSR
        LSR
        STA tmp
upper_half:
        LDA wx
        AND #$10
        BEQ left_half
        LDA tmp
        LSR
        LSR
        STA tmp
left_half:
        LDA tmp
        AND #3
        RTS

; ---- copied to RAM: they switch banks under their own feet
exit_code:                      ; back to the game's bank 0
        LDA g_bank
        AND #$10
        STA BANK_SWITCH
        JMP $FFE5
exit_end:
read2_code:                     ; A = byte at (ptr),Y in bank 2
        LDA g_bank
        AND #$10
        ORA #2
        STA BANK_SWITCH
        LDA (ptr),Y
        PHA
        LDA g_bank
        AND #$10
        ORA #4
        STA BANK_SWITCH
        PLA
        RTS
read2_end:

; ---- the game's own code, changed
; Screen refresh: bank 0 $FF90 went straight to $B178. Now it visits bank 4 first.
; After the bank switch the processor carries on at the same address in bank 4.
        .bank 0
        .org $FF54
        TXA
        PHA
        TYA
        PHA
        LDA g_bank
        AND #$10
        ORA #4
        STA BANK_SWITCH
        JMP $8000
        .org $FF90
        JMP $FF54
        .org $FFE5
        PLA
        TAY
        PLA
        TAX
        JMP $B178
        .bank 4
        .org $FF61
        JMP $8000

; Spider threads: the game draws a few pieces; carry on up from the last one
        .bank 3
        .org $F8F2
        JSR $FF34
        NOP
        NOP
        .org $FF34
        STY $68
        PHA
        LDA $44
        CLC
        ADC #4
        STA SPR_X
        LDA #$FF
        STA SPR_Y_HI
        LDA #$C9
        STA SPR_TILE
        LDA $5B
thread: SEC
        SBC #8
        STA $5B
        STA SPR_Y
        LDA $0432,X
        STA SPR_ATTR
        LDA $5B
        CMP #$88
        BCS thread
        PLA
        LDA $0504,X
        RTS
