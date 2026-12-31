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
BAND_SELECT = $4110         ; 0 above, 1 below, 2 left edge, 3 the column after it
;         ; 0 above, 1 below
BAND_COLUMN = $4111
BAND_ROW    = $4112
BAND_TILE   = $4113         ; also moves to the next column
BAND_COLORS = $4114
BAND_FINE_X = $4115
BAND_FINE_Y = $4116
BAND_CLEAR  = $4117         ; bits: 1 above, 2 below, 4 left edge
SPR_CLEAR   = $4120
SPR_X       = $4121
SPR_Y       = $4122
SPR_Y_HI    = $4123
SPR_TILE    = $4124
SPR_ATTR    = $4125         ; also adds the sprite

VIEW_ON     = $2F           ; tall view, extra sprites, no flicker, extra background, console sprite order
BANK_SWITCH = $8000
far_call    = $FF6D         ; the game's own: calls ($1B) in bank $1D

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
g_ppuctrl   = $01           ; bit 3 is only set for "THOU HATH DISCOVERED", which has a black page
g_screens   = $9D
g_screenrow = $05C6
g_room      = $065D
g_frames    = $07           ; counts frames; $09 counts every 256th
g_slow      = $09
g_blink     = $0A
g_level_w   = $3E           ; last screen column
g_draw_x    = $98           ; camera as the drawing code sees it
g_draw_y    = $9A
g_oam_next  = $68           ; next free entry of the sprite list, 0 = full

; Things in the level live in 30 slots, one array per property. 0 is the knight,
; $13-$1A are the doors, gems and creatures from the room's list.
s_type      = $04C8
s_x         = $03BA
s_x_hi      = $048C
s_y         = $03D8
s_y_hi      = $04AA
s_picture   = $0414
s_flip      = $03F6
s_color     = $0432
s_plain     = $0450         ; bit 7: palette 0 whatever s_color says
s_step      = $04E6
s_thread    = $0504
s_thing     = $0522         ; number in the room's list
s_away      = $057C         ; 0 = in the picture. Flyers are removed when it isn't
LIST_FIRST  = $13
LIST_END    = $1B
SLOTS       = $1E

; The room's list: a grid of 128 x 128 dots with at most one thing in each
l_grid      = $9F           ; number of the thing, or $80 and up for none
l_x         = $A1
l_y         = $A3
l_kind      = $A9
l_detail    = $AB
l_done      = $AE           ; bits of l_state that mean "in a slot" or "taken"
l_grid_from = $D2           ; the grid's first entry, and the one after its last
l_grid_to   = $D3
l_gridrow   = $05E6
l_state     = $0700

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

; the same bytes while sprites are drawn
dx          = $F2           ; place in the game's picture
dy          = $F4
part_x      = $F6
part_y      = $F8
part_tile   = $FA
color       = $FB

; ---- RAM. The game uses nothing from $06B3 on.
v_slot      = $06B3         ; a slot's properties while it is drawn or borrowed
ram_exit    = $06C0
ram_read2   = $06CC
ram_bank    = ram_read2+5   ; which bank it reads: 2, or 3 for sprite tables
v_on        = $06E3         ; 1 while the tall view is on
v_top       = $06E4         ; how far above the game's picture a thing still counts as seen
v_low       = $06E5         ; and below it (2 bytes)
v_collect   = $06E7         ; 1 while collecting sprites for the added area
v_seen      = $06E8         ; what s_away would be without the tall view
v_keep      = $06E9         ; bit 7: leave s_away as the game set it
v_drawn     = $06BE         ; not 0 when the game has drawn everything for the next picture
v_waiting   = $06BF         ; 1 while drawing things that have no slot yet
; Bands: the last 32 x 32 block and the last palette looked up, and where they are for.
; Without these every tile took the whole way through the level's tables.
v_block     = $06EA         ; address, high byte 0 = none
v_block_x   = $06EC         ; low bytes of wx, wy, the lowest 5 bits clear; 1 = nothing yet
v_block_y   = $06ED
v_color     = $06F0
v_color_x   = $06F1         ; the same with the lowest 4 bits clear
v_color_y   = $06F2
; The same bytes later on, for the things in the level:
v_row       = $06EA         ; grid cells
v_row_end   = $06EB
v_col       = $06EC
v_col_from  = $06ED
v_col_end   = $06EE
flipped     = $06EF         ; 1 while collecting a thing that is mirrored
v_zp        = $06F0         ; 16 bytes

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
        STA v_on
        STA v_drawn
        STA v_waiting
        STA SPR_CLEAR
        LDA #16
        STA v_top
        LDA #232
        STA v_low
        LDA #0
        STA v_low+1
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
        LDA g_ppuctrl
        AND #8
        BNE pads_done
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
        LDA #1
        STA v_on
        LDA pad_top
        CLC
        ADC #16
        STA v_top
        LDA #0                  ; never less than the game's own 232
        STA v_low+1
        LDA pad_bottom
        CLC
        ADC #PLAY_H
        STA v_low
        ROL v_low+1
        LDA v_low+1
        BNE low_ok
        LDA v_low
        CMP #232
        BCS low_ok
        LDA #232
        STA v_low
low_ok:
        LDA g_ppuctrl
        AND #8
        BEQ level_shown
        LDA #7                  ; black above and below, and nothing on top of it
        STA BAND_CLEAR
        LDA #0
        STA SPR_CLEAR
        STA v_drawn
        JMP bands_done
level_shown:

; The left edge. The console's tile map is just as wide as the picture, so the game hides
; the left 8 dots and loads what comes in at the right there. The core shows those dots, so
; this draws the level over them: two tile columns from top to bottom, of which 8 dots show.
; The second column goes first: cores before 3.0.6 only know one, and keep the last.
EDGE_ROWS   = 38
        LDA #1
        STA column
edge_column:
        CLC
        ADC #2                  ; A = column
        STA BAND_SELECT
        LDA g_cam_x
        AND #7
        STA BAND_FINE_X
        LDA g_cam_y
        SEC
        SBC pad_top
        STA wy
        LDA g_cam_y+1
        SBC #0
        STA wy+1
        LDA wy
        AND #7
        STA BAND_FINE_Y
        LDA wy
        AND #$F8
        STA wy
        LDA column
        ASL
        ASL
        ASL
        ADC g_cam_x
        STA wx
        LDA g_cam_x+1
        ADC #0
        STA wx+1
        LDA #1                  ; nothing looked up yet
        STA v_block_x
        STA v_color_x
        LDA #0
        STA row
next_edge_row:
        LDA row
        STA BAND_ROW
        LDA wy+1
        BMI edge_outside
        CMP level_h
        BCS edge_outside
        JSR level_tile
        PHA
        JSR level_colors
        STA BAND_COLORS
        PLA
        JMP edge_tile
edge_outside:
        LDA #0
        STA BAND_COLORS
edge_tile:
        STA BAND_TILE
        LDA wy
        CLC
        ADC #8
        STA wy
        BCC edge_same_screen
        INC wy+1
edge_same_screen:
        INC row
        LDA row
        CMP #EDGE_ROWS
        BNE next_edge_row
        DEC column
        BMI edge_done
        LDA column
        JMP edge_column
edge_done:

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
        LDA #1                  ; nothing looked up yet
        STA v_block_x
        STA v_color_x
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
; The 32 columns wrap around: while the camera is between two tiles, column 0 also shows at
; the right edge. At the left the edge layer covers it, so it gets what belongs at the right.
        INC wx+1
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
        LDA column
        BNE column_counted
        DEC wx+1
        LDA #1                  ; back where the low bytes are the same: look up anew
        STA v_block_x
        STA v_color_x
column_counted:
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
        JSR collect_sprites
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
        LDA wx
        AND #$E0
        CMP v_block_x
        BNE new_block
        LDA wy
        AND #$E0
        CMP v_block_y
        BNE new_block
        LDA v_block
        STA ptr
        LDA v_block+1
        STA ptr+1
        BEQ no_block
        JMP in_block
no_block:
        RTS                     ; A = 0
new_block:
        LDA wx
        AND #$E0
        STA v_block_x
        LDA wy
        AND #$E0
        STA v_block_y
        LDA #0
        STA v_block+1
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
        BCS map_ok
        LDA #0
        RTS
map_ok:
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
        STA v_block+1
        LDA ptr
        STA v_block
in_block:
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
        LDA wx
        AND #$F0
        CMP v_color_x
        BNE new_color
        LDA wy
        AND #$F0
        CMP v_color_y
        BNE new_color
        LDA v_color
        RTS
new_color:
        LDA wx
        AND #$F0
        STA v_color_x
        LDA wy
        AND #$F0
        STA v_color_y
        JSR look_up_color
        STA v_color
        RTS
look_up_color:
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

; ---- drawing
; The NES can only place sprites from line 0 to 239 of the game's picture, and the game
; draws nothing that is further than 16 lines outside. After the level strips, the
; game's own drawing loop is run once more to collect those sprites for the core's
; extra sprite list. It goes slot by slot, with everything it changes put back.
collect_sprites:
        LDA v_drawn             ; If the game drew nothing (a room that is starting, a
        BNE drawn               ; pause, a slow frame), its last sprites stay. So do these
        RTS
drawn:  LDA #0
        STA v_drawn
        STA v_waiting
        STA SPR_CLEAR
        LDX #15
keep_zp:
        LDY zp_list,X
        LDA $0000,Y
        STA v_zp,X
        DEX
        BPL keep_zp
        LDA g_bank
        AND #$18
        ORA #4
        STA g_bank              ; so that far calls come back here
        LDA #0
        STA g_oam_next          ; keeps the game from touching its own sprite list
        LDA #1
        STA v_collect

        LDX #1
each_slot:
        LDA s_type,X
        BEQ slot_empty
        JSR keep_slot
        JSR draw_slot
        JSR put_slot_back
slot_empty:
        INX
        CPX #SLOTS
        BNE each_slot
        JSR waiting_things
        JSR treasure
        JSR effects

        LDA #0
        STA v_collect
        LDA #2
        STA ram_bank
        LDX #15
zp_back:
        LDY zp_list,X
        LDA v_zp,X
        STA $0000,Y
        DEX
        BPL zp_back
        RTS
zp_list:                        ; what the game's drawing code changes
        .byte $00, $04, $05, $06, $1B, $1C, $1D, $44, $46, $5B, $5C, $64, $65, $66, $68, $92


; A slot's properties, kept in v_slot while it is drawn or borrowed
PROPERTIES  = 11
property_lo: .byte <s_type, <s_x, <s_x_hi, <s_y, <s_y_hi, <s_picture, <s_flip, <s_color, <s_plain, <s_step, <s_thread
property_hi: .byte >s_type, >s_x, >s_x_hi, >s_y, >s_y_hi, >s_picture, >s_flip, >s_color, >s_plain, >s_step, >s_thread

keep_slot:                      ; X = slot
        LDY #PROPERTIES-1
keep_one:
        JSR point_at_property
        STX tmp
        TYA
        PHA
        LDY tmp
        LDA (ptr),Y
        TAX
        PLA
        TAY
        TXA
        STA v_slot,Y
        LDX tmp
        DEY
        BPL keep_one
        RTS

put_slot_back:                  ; X = slot
        LDY #PROPERTIES-1
put_one:
        JSR point_at_property
        LDA v_slot,Y
        STY tmp
        PHA
        TXA
        TAY
        PLA
        STA (ptr),Y
        LDY tmp
        DEY
        BPL put_one
        RTS

point_at_property:              ; ptr = array number Y
        LDA property_lo,Y
        STA ptr
        LDA property_hi,Y
        STA ptr+1
        RTS

; Calls the game's drawing routine for the kind of thing in slot X. These are the
; choices of $FA3C and $FA56 in bank 3; slot $0C has kinds of its own.
draw_slot:
        LDY #0
        CPX #$0C
        BNE find_kind
        LDY #slot12-kinds
find_kind:
        LDA kinds,Y
        BEQ kind_found          ; 0 ends each list with the usual routine
        CMP s_type,X
        BEQ kind_found
        INY
        INY
        INY
        BNE find_kind
kind_found:
        LDA kinds+1,Y
        STA $1B
        LDA kinds+2,Y
        STA $1C
        LDA #3
        STA $1D
        JMP far_call
kinds:
        .byte $45, <$F99D, >$F99D
        .byte $4B, <$F877, >$F877, $4C, <$F877, >$F877, $4D, <$F877, >$F877
        .byte $37, <$FD06, >$FD06, $38, <$FD06, >$FD06, $39, <$FD06, >$FD06
        .byte $3A, <$F76F, >$F76F
        .byte $00, <$FA6C, >$FA6C
slot12: .byte $3A, <$F76F, >$F76F, $61, <$F914, >$F914, $63, <$F928, >$F928
        .byte $64, <$F944, >$F944, $65, <$F96F, >$F96F, $66, <$F986, >$F986
        .byte $00, <$FA77, >$FA77

; The game is about to draw the thing in slot X (from bank 3 $FA77, sometimes several
; times per thing). Returns to bank 3 with carry set if nothing is left to do.
draw_thing:
        JSR in_view
        LDA v_collect
        BNE collecting
        ROR                     ; carry set = in view
        EOR #$80
        STA v_keep
        CPX #LIST_FIRST         ; The game frees a list thing's slot when it is out of its
        BCC not_listed          ; own picture. There are only 8, so that must stay,
        CPX #LIST_END
        BCS not_listed
        LDY s_thing,X           ; except for what won't come back from the list (such as
        LDA l_state,Y           ; what a creature left behind), if another slot is free
        BPL as_before
        LDY #LIST_END-1
find_free:
        LDA s_type,Y
        BEQ not_listed
        DEY
        CPY #LIST_FIRST
        BCS find_free
as_before:
        LDA #$80
        STA v_keep
not_listed:
        CLC
        BCC leave
collecting:
        BCC not_in_view
        JSR collect_thing
not_in_view:
        SEC
leave:  LDA g_bank
        AND #$18
        ORA #3
        JMP to_bank3

; Carry set if the thing in slot X is in the tall view. dx, dy = its place in the
; game's picture, only stored while collecting.
in_view:
        LDA v_on
        BEQ out_of_view
        LDA s_x,X
        SEC
        SBC g_draw_x
        TAY
        LDA s_x_hi,X
        SBC g_draw_x+1
        JSR store_dx
        BEQ x_ok                ; -16 to 271, as in the game
        CMP #1
        BEQ x_right
        CMP #$FF
        BNE out_of_view
        CPY #$F0
        BCC out_of_view
        BCS x_ok
x_right:
        CPY #16
        BCS out_of_view
x_ok:   LDA s_y,X
        SEC
        SBC g_draw_y
        TAY
        LDA s_y_hi,X
        SBC g_draw_y+1
        JSR store_dy
        BMI above
        CMP v_low+1             ; below the top line: dy < v_low
        BNE y_far
        CPY v_low
y_far:  BCC seen
        BCS out_of_view
above:  CMP #$FF                ; above it: dy + v_top >= 0
        BNE out_of_view
        TYA
        CLC
        ADC v_top
        RTS
seen:   SEC
        RTS
out_of_view:
        CLC
        RTS

store_dx:                       ; Y, A = low, high. Keeps A, Y and the flags of A
        PHA
        LDA v_collect
        BEQ stored
        STY dx
        PLA
        STA dx+1
        RTS
store_dy:
        PHA
        LDA v_collect
        BEQ stored
        STY dy
        PLA
        STA dy+1
        RTS
stored: PLA
        RTS

; Queue the sprites of a thing that the NES can't place
collect_thing:
        LDA #3
        STA ram_bank
        LDA s_type,X
        CMP #$4B
        BCC no_thread
        CMP #$4E
        BCS no_thread
        JSR collect_thread
no_thread:
        ; Colors: palette, and mirrored sideways if bit 0 of s_flip is set
        LDA s_plain,X
        BMI plain
        LDA s_color,X
        AND #3
        BPL have_color
plain:  LDA #0
have_color:
        STA color
        LDA s_flip,X
        AND #1
        STA flipped
        BEQ not_mirrored
        LDA color
        EOR #$40
        STA color
not_mirrored:
        ; Its list of sprites: four tables of pointers, by s_picture bit 7 and s_flip bit 7
        LDA #<$F523
        STA ptr
        LDA s_picture,X
        ASL
        TAY
        LDA #0
        ROL
        STA tmp
        LDA s_flip,X
        ASL
        LDA #0
        ROL
        ASL
        ADC tmp
        ADC #>$F523
        STA ptr+1
        JSR ram_read2
        PHA
        INY
        JSR ram_read2
        STA ptr+1
        PLA
        STA ptr
        LDY #0
next_part:                      ; tile (0 = end), down, right, colors
        JSR ram_read2
        CMP #0
        BEQ parts_done
        STA part_tile
        INY
        JSR ram_read2
        INY
        JSR sign
        CLC
        ADC dy
        STA part_y
        LDA tmp
        ADC dy+1
        STA part_y+1
        JSR ram_read2
        INY
        LSR flipped             ; test, keeping it
        ROL flipped
        BCC as_is
        EOR #$FF
        CLC
        ADC #1
as_is:  JSR sign
        CLC
        ADC dx
        STA part_x
        LDA tmp
        ADC dx+1
        STA part_x+1
        JSR ram_read2
        INY
        STA tmp
        LDA part_x+1
        BNE next_part           ; off to the side
        JSR shown_by_game
        BCS next_part
        LDA flipped
        BNE mirrored
        LDA tmp
        ORA color
        JMP colored
mirrored:
        LDA tmp
        EOR color
colored:
        JSR queue_part
        JMP next_part
parts_done:
        RTS

sign:                           ; tmp = high byte of the signed number in A
        PHA
        ASL
        LDA #0
        SBC #0
        EOR #$FF
        STA tmp
        PLA
        RTS

; Carry set if the game shows this part itself: the thing has a slot, is in the game's
; own picture (-16 to 199) and the part is on lines 0 to 238
shown_by_game:
        LDA v_waiting
        BNE not_shown
        LDA dy+1
        BNE thing_above
        LDA dy
        CMP #200
        BCS not_shown
part_line:
        LDA part_y+1
        BNE not_shown
        LDA part_y
        CMP #239
        BCS not_shown
        SEC
        RTS
thing_above:
        CMP #$FF
        BNE not_shown
        LDA dy
        CMP #$F0
        BCS part_line
not_shown:
        CLC
        RTS

queue_part:                     ; part_x, part_y, part_tile, A = colors
        PHA
        LDA part_x
        STA SPR_X
        LDA part_y              ; sprites show one line lower than their number
        CLC
        ADC #1
        STA SPR_Y
        LDA part_y+1
        ADC #0
        STA SPR_Y_HI
        LDA part_tile
        STA SPR_TILE
        PLA
        STA SPR_ATTR
        RTS

; A spider's thread, from just above it to the top of the tall view
collect_thread:
        LDA dx
        CLC
        ADC #4
        STA part_x
        LDA dx+1
        ADC #0
        BNE thread_done
        LDA #$C9
        STA part_tile
        LDA dy
        STA part_y
        LDA dy+1
        STA part_y+1
thread_up:
        LDA part_y
        SEC
        SBC #8
        STA part_y
        LDA part_y+1
        SBC #0
        STA part_y+1
        BPL thread_piece
        LDA part_y
        CMP #256-EXTRA-8
        BCC thread_done
thread_piece:
        LDA s_color,X
        JSR queue_part
        JMP thread_up
thread_done:
        RTS

; ---- doors, gems and creatures that have no slot yet
; They get one when they come near the game's own picture. Until then, slot $1D is
; borrowed to draw them the way they look when they first appear.
BORROWED    = $1D
waiting_things:
        INC v_waiting
        LDX #BORROWED
        JSR keep_slot
        LDA #0
        STA s_plain,X
        STA s_thread,X
        LDA #2
        STA ram_bank

        LDA g_draw_y            ; rows from the top of the view
        SEC
        SBC v_top
        TAY
        LDA g_draw_y+1
        SBC #0
        BCS top_in_level
        LDA #0
        TAY
top_in_level:
        JSR grid_line
        STA v_row
        LDA g_draw_y            ; to the bottom
        CLC
        ADC v_low
        TAY
        LDA g_draw_y+1
        ADC v_low+1
        JSR grid_line
        STA v_row_end
        LDA level_h
        ASL
        SEC
        SBC #1
        CMP v_row_end
        BCS rows_in_level
        STA v_row_end
rows_in_level:
        LDA g_draw_x            ; columns from 16 dots left of the picture
        SEC
        SBC #16
        TAY
        LDA g_draw_x+1
        SBC #0
        BCS left_in_level
        LDA #0
        TAY
left_in_level:
        JSR grid_line
        STA v_col_from
        LDA g_draw_x            ; to 16 dots right of it
        CLC
        ADC #15
        TAY
        LDA g_draw_x+1
        ADC #1
        JSR grid_line
        STA v_col_end
        LDA g_level_w
        SEC
        ROL
        CMP v_col_end
        BCS next_grid_row
        STA v_col_end

next_grid_row:
        LDA v_col_from
        STA v_col
next_cell:
        LDX v_row
        LDA l_gridrow,X
        CLC
        ADC v_col
        CMP l_grid_from
        BCC cell_done
        CMP l_grid_to
        BCS cell_done
        TAY
        LDX #l_grid
        JSR read_list
        BMI cell_done
        TAY
        LDA l_state,Y
        AND l_done
        BEQ is_waiting
        BMI cell_done           ; taken, or in a slot:
        JSR just_put_in_slot
        BCC cell_done
is_waiting:
        JSR show_waiting
cell_done:
        LDA v_col
        INC v_col
        CMP v_col_end
        BCC next_cell
        LDA v_row
        INC v_row
        CMP v_row_end
        BCC next_grid_row

        LDA #0
        STA v_waiting
        LDX #BORROWED
        JMP put_slot_back

; At the edge of its own picture the game puts a thing in a slot and frees it again
; every other frame, before it has set its picture. Carry set if that is so for thing Y.
just_put_in_slot:
        LDX #LIST_END-1
find_slot:
        LDA s_type,X
        BEQ other_slot
        TYA
        CMP s_thing,X
        BNE other_slot
        LDA s_away,X
        BEQ other_slot
        LDA s_picture,X
        BEQ slot_found          ; with carry set by the CMP
other_slot:
        DEX
        CPX #LIST_FIRST
        BCS find_slot
slot_found:
        RTS

; The gems of the treasure rooms ($10 and up) are no things of the list: bank 2 $F7D1
; draws them straight from the room's table, which holds their number and then y and x
; of each, y counted from the room's second screen.
TREASURE_LO = $F84D             ; address of each room's table, high byte 0 = none
TREASURE_HI = $F86C
g_gem_taken = $059C
v_gem       = v_row
no_treasure:
        RTS
treasure:
        LDY g_room
        CPY #$10
        BCC no_treasure
        LDA #<TREASURE_LO
        STA ptr
        LDA #>TREASURE_LO
        STA ptr+1
        JSR ram_read2
        PHA
        LDA #<TREASURE_HI
        STA ptr
        LDA #>TREASURE_HI
        STA ptr+1
        JSR ram_read2
        STA ptr+1
        PLA
        STA ptr
        LDA ptr+1
        BEQ no_treasure
        LDY #0
        JSR ram_read2
        STA v_gem
next_gem:
        DEC v_gem
        BMI treasure_done
        LDX v_gem
        LDA g_gem_taken,X
        BNE next_gem
        TXA                     ; colors run through the four palettes
        ASL
        TAY
        INY
        LDA g_blink
        LSR
        LSR
        CLC
        ADC v_gem
        AND #3
        STA color
        JSR ram_read2           ; dy = y + 256 - camera - 4
        SEC
        SBC #4
        TAX
        LDA #1
        SBC #0
        STA tmp
        TXA
        SEC
        SBC g_draw_y
        STA part_y
        LDA tmp
        SBC g_draw_y+1
        STA part_y+1
        INY
        JSR ram_read2
        SEC
        SBC #8
        STA part_x
        LDX #0
next_gem_part:
        LDA gem_tiles,X
        STA part_tile
        JSR treasure_part
        LDA part_x              ; left, right, and 8 lower in between
        CLC
        ADC gem_right,X
        STA part_x
        LDA part_y
        CLC
        ADC gem_down,X
        STA part_y
        BCC gem_y_ok
        INC part_y+1
gem_y_ok:
        INX
        CPX #3
        BNE next_gem_part
        BEQ next_gem
gem_tiles: .byte $E9, $DB, $E8
gem_right: .byte 8, 256-4, 0
gem_down:  .byte 0, 8, 0

treasure_part:
        LDA part_y+1
        BEQ in_same_screen
        CMP #1                  ; just below 255 lines
        BEQ treasure_queue
        CMP #$FF                ; just above the picture
        BNE treasure_done
        LDA part_y
        CMP #256-EXTRA-8
        BCS treasure_queue
treasure_done:
        RTS
in_same_screen:
        LDA part_y
        CMP #239
        BCC treasure_done       ; the game shows it
treasure_queue:
        LDA color
        JMP queue_part

; Points and sparkles: 8 places with a kind (bit 7: none), x and y in the game's picture,
; drawn by bank 2 $FA6D. They rise, and above the picture their y goes on from 255 down.
g_effect    = $01B2
g_effect_x  = $01A2
g_effect_y  = $01AA
effects:
        LDA #>EFFECT_TILE1
        STA ptr+1
        LDX #7
next_effect:
        LDY g_effect,X
        BMI effect_done
        LDA g_effect_y,X
        CMP #208
        BCC effect_done         ; in the picture, or over the status bar
        STA part_y
        LDA #$FF
        STA part_y+1
        LDA #<EFFECT_LEFT
        STA ptr
        JSR ram_read2
        CLC
        ADC g_effect_x,X
        STA part_x
        LDA #<EFFECT_TILE1
        STA ptr
        JSR ram_read2
        STA part_tile
        LDA effect_shape,Y      ; where its list of parts starts
        TAY
next_effect_part:
        LDA effect_parts,Y      ; colors; $FF ends the list
        CMP #$FF
        BEQ effect_done
        CMP #$04                ; 4: they run through the palettes
        BNE steady_color
        LDA g_frames
        LSR
        LSR
        AND #3
steady_color:
        JSR queue_part
        LDA effect_parts+1,Y    ; next part: right,
        CLC
        ADC part_x
        STA part_x
        LDA effect_parts+2,Y    ; down,
        CLC
        ADC part_y
        STA part_y
        BCC effect_y_ok
        INC part_y+1
effect_y_ok:
        LDA effect_parts+3,Y    ; tile, 0 = the same again
        BEQ same_tile
        STA part_tile
same_tile:
        INY
        INY
        INY
        INY
        BNE next_effect_part
effect_done:
        DEX
        BPL next_effect
        RTS
EFFECT_LEFT  = $FC77
EFFECT_TILE1 = $FC8A
effect_shape:                   ; kinds 0 to $12
        .byte 0, 0, 0, two_9-effect_parts, two_9-effect_parts, two_9-effect_parts
        .byte three-effect_parts, three-effect_parts, three-effect_parts, gem_shape-effect_parts
        .byte ring-effect_parts, ring-effect_parts, ring-effect_parts, ring-effect_parts
        .byte one-effect_parts, one-effect_parts, one-effect_parts, one-effect_parts
        .byte three_9-effect_parts
effect_parts:
        .byte 2, 8, 0, $FC,  2, 0, 0, 0, $FF
two_9:  .byte 2, 8, 0, $F9,  2, 0, 0, 0, $FF
three:  .byte 2, 8, 0, $F9,  2, 8, 0, $FC,  2, 0, 0, 0, $FF
three_9: .byte 2, 8, 0, $F9,  2, 8, 0, $F9,  2, 0, 0, 0, $FF
gem_shape: .byte 4, 8, 0, $DB,  4, 256-4, 8, $E8,  4, 0, 0, 0, $FF
ring:   .byte $42, 8, 0, 0,  $02, 256-8, 8, 0,  $C2, 8, 0, 0,  $82, 0, 0, 0, $FF
one:    .byte 2, 0, 0, 0, $FF

grid_line:                      ; A = (A, Y) / 128
        STA tmp
        TYA
        ASL
        LDA tmp
        ROL
        RTS

read_list:                      ; A = byte Y of the list whose pointer is at X
        LDA $00,X
        STA ptr
        LDA $01,X
        STA ptr+1
        JMP ram_read2

; Draw thing Y of the room's list
show_waiting:
        LDX #l_x
        JSR read_list
        STA s_x+BORROWED
        LDX #l_y
        JSR read_list
        STA s_y+BORROWED
        LDA v_col
        LSR
        STA s_x_hi+BORROWED
        LDA v_row
        LSR
        STA s_y_hi+BORROWED
        LDX #l_detail
        JSR read_list
        STA part_tile           ; its detail byte, for look_up
        STY part_x
        LDX #l_kind
        JSR read_list
        JSR look_up
        BCC not_waiting
        LDX #BORROWED
        JSR draw_slot
        LDA #2
        STA ram_bank
not_waiting:
        RTS

; How kind A looks: fills in the borrowed slot. Carry clear = nothing to see
look_up:
        STA tmp
        ASL
        ADC tmp
        TAY
        LDA looks,Y
        BEQ unseen
        STA s_type+BORROWED
        LDA looks+1,Y
        STA s_picture+BORROWED
        LDA looks+2,Y
        STA s_color+BORROWED
        LDA #0
        STA s_flip+BORROWED
        LDA #4                  ; an eye looks straight ahead
        STA s_step+BORROWED
        LDY #special_end-special-3
find_special:                   ; some kinds need more than the table
        LDA special,Y
        CMP s_type+BORROWED
        BEQ special_kind
        DEY
        DEY
        DEY
        BPL find_special
as_listed:
        SEC
        RTS
unseen: CLC
        RTS
special_kind:
        LDA special+1,Y
        STA ptr
        LDA special+2,Y
        STA ptr+1
        JMP (ptr)
special:
        .byte $0B, <gem, >gem
        .byte $0D, <guard, >guard
        .byte $12, <door, >door
        .byte $1F, <skull, >skull
        .byte $2B, <sleeper, >sleeper
        .byte $3B, <platform, >platform
        .byte $5E, <flame, >flame
special_end:

gem:    LDA part_tile
        BPL own_color
        LDA #3
        STA s_color+BORROWED
        BNE as_listed
own_color:
        LDA s_color+BORROWED
        CMP #3
        BNE as_listed
        LDA $D4                 ; these come and go once $D4 is set
        JMP seen_if_0

sleeper:
        LDA part_tile
        AND #$80
seen_if_0:
        BEQ as_listed
        BNE unseen

skull:  LDA g_frames            ; flashes
        AND #4
        BNE skull_white
        LDA part_x
        AND #1
        CLC
        ADC #1
        BNE set_color
skull_white:
        LDA #3
set_color:
        STA s_color+BORROWED
        SEC
        RTS

flame:  LDA g_mode
        CMP #3
        BCC flame_small
        LDA g_blink
        LSR
        LSR
        AND #1
        ORA #$FE
        STA s_picture+BORROWED
        LDA #1
        BNE set_color
flame_small:
        SEC
        RTS

platform:                       ; there only part of the time
        LDA g_slow
        AND part_tile
        BNE seen_if_0
        LDA s_color+BORROWED
        CMP $7D
        BNE door_shut
        CLC
        RTS

door:   LDY s_color+BORROWED    ; flashes if the knight can open it
        LDA $0630,Y             ; has the key of this color?
        BEQ door_shut
        LDA part_tile
        CMP #5
        BCS far_door
        TAY
        LDA $062B,Y
        BEQ door_flash
        LDA #9
far_door:
        CMP $78
        BNE door_flash
door_shut:
        SEC
        RTS
door_flash:
        LDA g_frames
        LSR
        LSR
        LSR
        AND #1
        CLC
        ADC #$61
set_picture:
        STA s_picture+BORROWED
        SEC
        RTS

guard:  LDA part_tile
        AND #$10
        BEQ faces_left
        INC s_flip+BORROWED
faces_left:
        LDA $0628               ; which creatures live in this part of the game
        CMP #$0F
        BEQ guard_0f
        CMP #$DC
        BEQ guard_dc
        LDA $0629
        CMP #$1E
        BEQ door_shut           ; as listed
        CMP #$5F
        BEQ guard_5f
        LDA #$72
        BNE set_picture
guard_5f:
        LDA #$F8
        BNE set_picture
guard_0f:
        LDA #3
        STA s_color+BORROWED
        LDA s_flip+BORROWED
        EOR #1
        STA s_flip+BORROWED
        LDA g_frames
        LSR
        LSR
        LSR
        LSR
        LSR
        TAY
        LDA guard_steps,Y
        JMP set_picture
guard_dc:
        LDA #1
        STA s_color+BORROWED
        LDA g_frames
        LSR
        LSR
        LSR
        AND #1
        CLC
        ADC #$B9
        JMP set_picture
guard_steps:
        .byte $F2, $F3, $F4, $F7, $FD, $F5, $F5, $F6

looks:                          ; type, picture, palette of each kind; type 0 = hidden
        .byte $0B,$1E,0, $0B,$1E,1, $0B,$1E,2, $0B,$1E,3
        .byte $0C,$1F,0, $0C,$1F,1, $0C,$1F,2
        .byte $0D,$91,2
        .byte $12,$60,0, $12,$60,1, $12,$60,2
        .byte $1D,$94,1
        .byte $3B,$95,0, $3B,$95,1, $3B,$95,2
        .byte $1F,$96,1
        .byte $2B,$AB,0
        .byte $00,$00,0, $00,$00,0, $00,$00,0
        .byte $45,$01,0
        .byte $58,$6E,0
        .byte $00,$00,0
        .byte $5E,$FD,0
        .byte $6B,$82,2, $6C,$D7,2
        .byte $00,$00,0, $00,$00,0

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

; Drawing a thing: bank 3 $FA77, X = slot. See "drawing" above.
; Collecting: bank 4 does it all. Playing: the game's own drawing, then s_away is set
; to 0 for things that are only in the taller view.
        .bank 3
        .org $FA77
        JMP draw_hook
        .org $FF34
draw_hook:
        LDA #2                  ; everything in between costs the game no time
        STA FREE_TIME
        LDA g_bank
        AND #$18
        ORA #4
        STA BANK_SWITCH         ; carries on in bank 4, comes back at from_bank4
own_drawing:
        LDA s_x,X               ; what was at $FA77
        JMP $FA7A
from_bank4:
        BCS hook_done
        LDA #0
        STA FREE_TIME
        JSR own_drawing
        LDA s_away,X
        STA v_seen
        LDA v_keep
        BMI hook_done
        STA s_away,X
hook_done:
        RTS
draw_all:                       ; the game's drawing loop, called through $8009
        JSR $F9CB
        INC v_drawn
        RTS
        .org $8009
        JMP draw_all
        .bank 4
        .org own_drawing
        JMP draw_thing
to_bank3:
        STA BANK_SWITCH

; The spider's thread is drawn by where the spider really is
        .bank 3
        .org $F87A
        LDA v_seen
        .org $F8E6
        LDA v_seen
        .org $F8FC
        LDA v_seen

; New flyers start just outside the tall view: above it, or below it. The game used
; the camera - 16 and + 232.
        .bank 0
        .org $A629
        JSR below_view
        LDA g_cam_y+1
        ADC v_low+1
        JMP $A635
        .org $A641
        JSR above_view
        JMP $A50B
above_view:
        LDA g_cam_y
        SEC
        SBC v_top
        STA s_y,X
        JMP above_high
        .org $A4A1              ; spiders
        JSR above_view
        JMP $A4B0
above_high:
        LDA g_cam_y+1
        SBC #0
        STA s_y_hi,X
        RTS
        .org $FFEC
below_view:
        LDA g_cam_y
        CLC
        ADC v_low
        STA s_y,X
        RTS
