; ================================================================
;  MODULE 1 - CORE
;  Written by: Member 1 - Sidra Noureen (25F-3020)
;  Manual modules: 1, 7, 8, 14, 15
;  Contains: start-up, main loop, keyboard and timer interrupts, game states, screens
; ================================================================

; ======================= start ==================================
start:
    cld
    mov ax, cs
    add ax, 0x1000                      ; the 64 KB segment after our program is free
    mov [bufseg], ax                    ; it holds the off-screen frame buffer

; copy the BIOS 8x8 font into our font table
    push ds
    mov ax, 0x1130
    mov bh, 3
    int 0x10                            ; es:bp -> BIOS 8x8 font
    mov si, bp
    push es
    pop ds                              ; ds:si = BIOS font
    push cs
    pop es                              ; es:di = our table
    mov di, font
    mov cx, 1024                        ; 128 characters x 8 bytes
    rep movsb
    pop ds

; sprite pixels '.' become colour 0 (transparent)
    mov si, spr_start
    mov cx, spr_end-spr_start
.sprite_loop:
    cmp byte [si], '.'
    jne .sprite_next
    mov byte [si], 0
.sprite_next:
    inc si
    loop .sprite_loop

; map letters become tile codes (position of the letter in tilechars)
    mov si, map_orig
    mov cx, MAP_W*MAP_H
.map_loop:
    push cx
    mov al, [si]
    mov di, tilechars
    mov cx, 14
    repne scasb                         ; search the letter in tilechars
    sub di, tilechars+1                 ; di = position of the letter
    mov ax, di
    mov [si], al
    inc si
    pop cx
    loop .map_loop

    mov ax, 0x0013
    int 0x10                            ; VGA mode 13h: 320 x 200, 256 colours
    call SetPalette
    call LoadHiScore                    ; bonus: read the saved high score

; save the old keyboard and timer handlers, then install ours
    mov ax, 0x3509
    int 0x21                            ; es:bx = old INT 9 handler
    mov [oldkb], bx
    mov [oldkb+2], es
    mov ax, 0x3508
    int 0x21                            ; es:bx = old INT 8 handler
    mov [oldtimer], bx
    mov [oldtimer+2], es
    push cs
    pop es
    mov dx, KbdISR
    mov ax, 0x2509
    int 0x21                            ; ds:dx = new INT 9 handler
    mov dx, TimerISR
    mov ax, 0x2508
    int 0x21
    ; timer channel 0 at 30 ticks per second
    mov al, 0x36
    out 0x43, al                        ; channel 0, low byte then high byte
    mov ax, TIMER_DIV
    out 0x40, al
    mov al, ah
    out 0x40, al

; ======================= main loop ==============================
; Every timer tick runs one update of the current state. If drawing
; was slow and ticks were missed, extra updates are run so the game
; speed stays the same on every PC. Then the frame is drawn once.
mainloop:
    call WaitTick                       ; ax = ticks passed since last time
    mov cx, ax
.update_loop:
    inc word [frame]
    mov bx, [state]
    shl bx, 1                           ; word table
    call [updtab+bx]                    ; update procedure of this state
    call UpdatePopups                   ; bonus: floating score numbers rise
    cmp word [state], ST_EXIT
    je quit
    loop .update_loop
    mov bx, [state]
    shl bx, 1
    call [drawtab+bx]                   ; draw procedure of this state
    call CopyBuffer                     ; show the finished frame
    call SoundTick                      ; bonus: next note of the sound effect
    jmp mainloop

; quit - give everything back to DOS (timer rate, both vectors, text mode)
quit:
    call CheckHiScore                   ; bonus: save the best score before leaving
    call SoundOff                       ; bonus: speaker off on every exit
    mov al, 0x36
    out 0x43, al
    xor al, al
    out 0x40, al                        ; divisor 0 = 65536: normal 18.2 Hz
    out 0x40, al
    push ds
    lds dx, [oldtimer]                  ; ds:dx = old timer handler
    mov ax, 0x2508
    int 0x21
    pop ds
    push ds
    lds dx, [oldkb]
    mov ax, 0x2509
    int 0x21
    pop ds
    mov ax, 0x0003
    int 0x10                            ; back to text mode
    mov ax, 0x4c00
    int 0x21

; ======================= interrupts =============================
; KbdISR - INT 9: reads a scan code and updates the key table
; in: port 0x60   out: keys, lastkey   changes: none
; A key that is already held (keyboard repeat) is ignored, so
; lastkey only reports a fresh key press.
KbdISR:
    push ax
    push bx
    in al, 0x60                         ; scan code from the keyboard
    cmp al, 0xe0
    je .key_done                        ; arrow key prefix byte: ignore it
    mov bl, al
    and bx, 0x007f                      ; bx = key number (release bit removed)
    test al, 0x80                       ; bit 7 set = key released
    jnz .key_release
    cmp byte [cs:keys+bx], 0
    jne .key_done                       ; already held: this is key repeat
    mov byte [cs:keys+bx], 1
    mov [cs:lastkey], al                ; last key pressed (used by menus)
    jmp .key_done
.key_release:
    mov byte [cs:keys+bx], 0
.key_done:
    mov al, 0x20
    out 0x20, al                        ; end of interrupt
    pop bx
    pop ax
    iret

; TimerISR - INT 8: counts game ticks (30 per second)
; The old BIOS handler is chained only every 65536 PIT counts, so the
; DOS clock still runs at its normal speed.   changes: none
TimerISR:
    push ax
    inc word [cs:ticks]
    mov ax, TIMER_DIV
    add [cs:tickacc], ax
    jc .chain_bios                      ; carry: a normal 18.2 Hz tick has passed
    mov al, 0x20
    out 0x20, al                        ; end of interrupt
    pop ax
    iret
.chain_bios:
    pop ax
    jmp far [cs:oldtimer]               ; old handler sends EOI and does IRET

; WaitTick - waits for the next timer tick
; in: none   out: ax = ticks passed (1 to 4)   changes: ax
WaitTick:
    hlt                                 ; sleep until an interrupt arrives
    mov ax, [ticks]
    sub ax, [lasttick]
    jz WaitTick                         ; no new tick yet
    add [lasttick], ax
    cmp ax, 4
    jbe .tick_ok
    mov ax, 4                           ; never catch up more than 4 frames
.tick_ok:
    ret

; ======================= game states ============================
; TitleUpd - Up/Down move the highlight, Enter selects, Esc exits
; in: lastkey   out: state   changes: none
TitleUpd:
    pusha
    mov al, [lastkey]
    mov byte [lastkey], 0
    cmp al, K_UP
    je .toggle_item
    cmp al, K_DOWN
    jne .check_select
.toggle_item:
    call SfxMenu                        ; bonus: menu sound
    xor word [menusel], 1               ; toggle START GAME / EXIT
    jmp .title_done
.check_select:
    cmp al, K_ESC
    je .exit_game
    cmp al, K_ENTER
    jne .title_done
    cmp word [menusel], 0
    jne .exit_game
    call NewGame
    jmp .title_done
.exit_game:
    mov word [state], ST_EXIT
.title_done:
    popa
    ret

; TitleDraw - title screen with the menu and team details
; in: menusel   out: frame buffer   changes: none
TitleDraw:
    pusha
    push SKY
    call ClearBuffer
    mov cx, 20                          ; two rows of ground tiles
    xor ax, ax
.ground_loop:
    push ax
    push 10
    push T_GROUND
    call DrawTile
    push ax
    push 11
    push T_GROUND
    call DrawTile
    add ax, 16
    loop .ground_loop
    push 40
    push 14
    push 240
    push 52
    call DrawBox
    mov cx, 52                          ; dotted line between the title rows
    mov ax, 58
.dot_loop:
    push ax
    push 40
    push WHITE
    call PutPixel
    add ax, 4
    loop .dot_loop
    push title_list
    call DrawList
    mov ax, YELLOW                      ; selected item yellow, the other white
    mov bx, WHITE
    mov dx, 84                          ; y of the '>' arrow
    cmp word [menusel], 0
    je .draw_menu
    xchg ax, bx
    mov dx, 100
.draw_menu:
    push 120
    push 84
    push ax
    push s_start
    call DrawString
    push 144
    push 100
    push bx
    push s_exit
    call DrawString
    push 104
    push dx
    push YELLOW
    push '>'
    call DrawChar
    push 48                             ; Mario and a Goomba on the ground
    push 144
    push spr_mstand
    push 0
    call DrawSprite
    push 256
    push 144
    push spr_goomba
    push 0
    call DrawSprite
    push 100                            ; bonus: high score line on the title
    push 70
    push 172
    push BLACK
    push 0
    call DrawHiScore
    popa
    ret

; NewGame - score, coins and lives for a new game, then the level
; in: none   out: game variables   changes: none
NewGame:
    call NewGameHook                    ; bonus: start sound, clear "new record"
    mov word [scorelo], 0
    mov word [scorehi], 0
    mov word [coins], 0
    mov word [lives], 3
    call ResetLevel
    mov word [state], ST_PLAY
    ret

; ResetLevel - map, enemies, Mario, camera and clock for a new life
; in: none   out: level variables   changes: none
ResetLevel:
    pusha
    mov si, map_orig                    ; working map = original map
    mov di, map
    mov cx, MAP_W*MAP_H
    rep movsb                           ; one block move restores every block
    mov di, enemies                     ; empty the enemy table
    mov cx, MAXEN*ESIZE/2
    xor ax, ax
    rep stosw
    mov di, hero                        ; empty Mario's record
    mov cx, ESIZE/2
    rep stosw
    mov di, popups                      ; bonus: no floating numbers left
    mov cx, MAXPOP*PSIZE/2
    rep stosw
    mov si, enstart                     ; place the enemies from the start table
    mov di, enemies
.place_enemy:
    lodsw                               ; type (0 = end of the table)
    or ax, ax
    jz .place_mario
    or al, 0x80                         ; waiting until the camera comes near
    mov [di+E_TYPE], al
    lodsw
    mov [di+E_X], ax
    mov word [di+E_Y], 144              ; standing on the ground (row 9)
    mov word [di+E_H], 16
    mov ax, GOOMBAV
    cmp byte [di+E_TYPE], EN_KOOPA+0x80
    jne .set_speed
    mov ax, KOOPAV
.set_speed:
    mov [di+E_VX], ax                   ; enemies walk to the left
    add di, ESIZE
    jmp .place_enemy
.place_mario:
    mov word [hero+E_X], 32             ; Mario at the level start, Small
    mov word [hero+E_Y], 144
    mov word [hero+E_H], 16
    mov word [hp], 1
    mov word [camx], 0
    mov word [gtime], 300
    mov word [secticks], 0
    mov word [invuln], 0
    mov word [chain], 0
    mov word [facing], 0
    mov word [poptime], 0
    mov word [hidehero], 0
    mov byte [touchflag], 0
    mov byte [jumplock], 1
    mov byte [lastkey], 0
    popa
    ret

; PlayUpd - one frame of the game (order of Section 5.13)
; in: keys   out: game variables   changes: none
PlayUpd:
    pusha
    mov al, [lastkey]
    cmp al, K_P
    jne .check_esc
    mov word [state], ST_PAUSE
    jmp .clear_key
.check_esc:
    cmp al, K_ESC
    jne .check_debug_t
    call CheckHiScore                   ; bonus: keep the best score when leaving a game
    mov word [state], ST_TITLE
    jmp .clear_key
.check_debug_t:
    cmp al, K_T
    jne .check_debug_c
    mov word [gtime], 5                 ; debug key T: 5 seconds left
    jmp .clear_key
.check_debug_c:
    cmp al, K_C
    jne .run_frame
    mov word [coins], 99                ; debug key C: 99 coins
.clear_key:
    mov byte [lastkey], 0
    cmp word [state], ST_PLAY
    jne .play_done
.run_frame:
    call UpdateMario
    call UpdateEnemies
    call HeroVsEnemies
    cmp word [state], ST_PLAY           ; Mario may have died
    jne .play_done
    call UpdateClock
    cmp word [state], ST_PLAY
    jne .play_done
    cmp word [hero+E_Y], MAP_H*16       ; top of Mario below the map: pit
    jl .check_flag
    push 0
    call StartDeath
    jmp .play_done
.check_flag:
    cmp byte [touchflag], 0
    je .move_camera
    call StartWin
    jmp .play_done
.move_camera:
    call UpdateCamera
.play_done:
    popa
    ret

; PauseUpd - P resumes the game, Esc goes back to the title
; in: lastkey   out: state   changes: none
PauseUpd:
    pusha
    mov al, [lastkey]
    mov byte [lastkey], 0
    cmp al, K_P
    jne .check_esc
    mov word [state], ST_PLAY
.check_esc:
    cmp al, K_ESC
    jne .pause_done
    call CheckHiScore                   ; bonus: keep the best score when leaving a game
    mov word [state], ST_TITLE
.pause_done:
    popa
    ret

; PauseDraw - frozen game picture with a PAUSED box
; in: none   out: frame buffer   changes: none
PauseDraw:
    call DrawGame
    push 76
    push 76
    push 168
    push 44
    call DrawBox
    push pause_list
    call DrawList
    ret

; DyingUpd - death animation: Mario falls with gravity, no collisions
; in: timer   out: state   changes: none
DyingUpd:
    pusha
    mov byte [lastkey], 0
    mov ax, [hero+E_VY]
    add ax, GRAVITY
    mov [hero+E_VY], ax
    cwd
    add [hero+E_YF], ax                 ; 8.8 speed added to the position
    adc [hero+E_Y+1], dl
    dec word [timer]
    jnz .dying_done
    dec word [lives]
    mov word [state], ST_OVER
    call HiScoreOnDeath                 ; bonus: game over tune + high score check
    cmp word [lives], 0
    je .dying_done
    mov word [state], ST_LOST
    mov word [timer], 60                ; life-lost screen for 2 seconds
.dying_done:
    popa
    ret

; LostUpd - after 2 seconds the level restarts
; in: timer   out: state   changes: none
LostUpd:
    dec word [timer]
    jnz .lost_done
    call ResetLevel
    mov word [state], ST_PLAY
.lost_done:
    ret

; LostDraw - black screen with the world name and lives left
; in: lives   out: frame buffer   changes: none
LostDraw:
    push BLACK
    call ClearBuffer
    push 100
    push 56
    push 120
    push 68
    call DrawBox
    push 128
    push 92
    push spr_mstand
    push 0
    call DrawSprite
    push lost_list
    call DrawList
    ret

; WinUpd - Mario slides down the pole, then enters the castle
; in: timer   out: state, score   changes: none
WinUpd:
    pusha
    mov byte [lastkey], 0
    mov ax, [hero+E_Y]
    add ax, [hero+E_H]                  ; ax = feet
    cmp ax, 144
    jge .enter_castle
    add word [hero+E_Y], 3              ; slide down to the base block
    jmp .win_done
.enter_castle:
    mov word [hidehero], 1              ; Mario has gone into the castle
    dec word [timer]
    jnz .win_done
    mov ax, [scorelo]                   ; remember the score before the bonus
    mov [prelo], ax
    mov ax, [scorehi]
    mov [prehi], ax
    mov ax, [gtime]
    mov bx, 50
    mul bx                              ; time bonus = seconds left x 50
    mov [bonus], ax
    push ax
    call AddScore
    mov word [state], ST_DONE
    call CheckHiScore                   ; bonus: save the score if it is a record
.win_done:
    popa
    ret

; EnterUpd - Enter returns to the title (level complete, game over)
; in: lastkey   out: state   changes: none
EnterUpd:
    cmp byte [lastkey], K_ENTER
    jne .enter_done
    mov word [state], ST_TITLE
.enter_done:
    mov byte [lastkey], 0
    ret

; DoneDraw - level complete screen: score, coins, time bonus, final score
; in: none   out: frame buffer   changes: none
DoneDraw:
    pusha
    push NAVY
    call ClearBuffer
    push 16
    push 20
    push 288
    push 170
    push YELLOW
    call FillRect                       ; yellow border
    push 19
    push 23
    push 282
    push 164
    push NAVY
    call FillRect                       ; dark inside
    push done_list
    call DrawList
    push word [bonus]
    call CountDigits                    ; ax = number of digits of the bonus
    push 248
    push 108
    push WHITE
    push 0
    push word [bonus]
    push ax
    call DrawNumber                     ; time left x 50 = bonus
    push 176
    push 126
    push WHITE
    push 0
    push word [bonus]
    push ax
    call DrawNumber                     ; time bonus
    push 48                             ; bonus: high score line on level complete
    push 56
    push 160
    push YELLOW
    push 1
    call DrawHiScore
    popa
    ret

; OverDraw - game over screen with the final score
; in: none   out: frame buffer   changes: none
OverDraw:
    push BLACK
    call ClearBuffer
    push 60
    push 60
    push 200
    push 80
    call DrawBox
    push over_list
    call DrawList
    push 72                             ; bonus: high score line on game over
    push 88
    push 192
    push YELLOW
    push 1
    call DrawHiScore
    ret


