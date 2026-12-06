; ================================================================
;  MODULE 3 - HERO, COLLISION AND SCORE
;  Written by: Member 1 - Sidra Noureen (25F-3020)
;  Manual modules: 3 (map lookup), 6 (camera), 9, 10, 12, 13 (score)
;  Contains: Mario movement, tile collision, blocks, coins, camera, clock, score
; ================================================================

; UpdateMario - keys, speed, jump, movement with tile collision
; in: keys   out: hero record   changes: none
UpdateMario:
    pusha
    ; ---- horizontal speed ----
    mov bx, MAXWALK                     ; bx = speed limit
    cmp byte [keys+K_SHIFT], 0
    je .read_keys
    mov bx, MAXRUN                      ; Shift held: run
.read_keys:
    mov ax, [hero+E_VX]
    cmp byte [keys+K_RIGHT], 0
    je .check_left
    mov word [facing], 0
    add ax, ACCEL
    cmp ax, 0
    jge .limit_speed
    add ax, ACCEL                       ; still moving left: brake faster
    jmp .limit_speed
.check_left:
    cmp byte [keys+K_LEFT], 0
    je .no_direction
    mov word [facing], 1
    sub ax, ACCEL
    cmp ax, 0
    jle .limit_speed
    sub ax, ACCEL                       ; still moving right: brake faster
    jmp .limit_speed
.no_direction:
    cmp ax, 0                           ; no direction key: friction
    je .limit_speed
    jl .slow_down_left
    sub ax, FRICTION
    jge .limit_speed
    xor ax, ax
    jmp .limit_speed
.slow_down_left:
    add ax, FRICTION
    jle .limit_speed
    xor ax, ax
.limit_speed:
    cmp ax, bx                          ; limit the speed to -bx .. +bx
    jle .limit_left
    mov ax, bx
.limit_left:
    neg bx
    cmp ax, bx
    jge .save_speed
    mov ax, bx
.save_speed:
    mov [hero+E_VX], ax
    ; ---- jump: only from the ground, Space released between jumps ----
    cmp byte [keys+K_SPACE], 0
    jne .check_jump_lock
    mov byte [jumplock], 0
    cmp word [hero+E_VY], JUMPCUT       ; Space released while rising fast:
    jge .move_x
    mov word [hero+E_VY], JUMPCUT       ; cut the jump (variable height)
    jmp .move_x
.check_jump_lock:
    cmp byte [jumplock], 0
    jne .move_x
    cmp byte [hero+E_GND], 0
    je .move_x                          ; no double jump
    mov word [hero+E_VY], JUMPV
    mov byte [jumplock], 1
    call SfxJump                        ; bonus: jump sound
.move_x:
    ; ---- move one axis at a time ----
    mov ax, [hero+E_Y]
    mov [oldy], ax                      ; kept for the stomp test
    push hero
    call MoveX
    jnc .move_y
    mov word [hero+E_VX], 0             ; wall in front
.move_y:
    push hero
    call MoveY
    jnc .check_landing
    call SfxBump                        ; bonus: head bump sound
    mov ax, [hero+E_X]                  ; head hit a tile: trigger the block
    add ax, 8                           ; above the centre of the head
    push ax
    mov ax, [hero+E_Y]
    dec ax
    push ax
    call HitBlock
.check_landing:
    cmp byte [hero+E_GND], 0
    je .check_right_end
    mov word [chain], 0                 ; landing resets the stomp chain
.check_right_end:
    cmp word [hero+E_X], LEVEL_PX-16
    jle .collect_points
    mov word [hero+E_X], LEVEL_PX-16    ; right end of the level
    mov word [hero+E_VX], 0
.collect_points:
    ; ---- coins and flag pole at the four corners of the hitbox ----
    mov ax, [hero+E_X]
    add ax, 2
    mov bx, [hero+E_Y]
    push ax
    push bx
    call CheckPoint
    add ax, 11
    push ax
    push bx
    call CheckPoint
    add bx, [hero+E_H]
    dec bx
    push ax
    push bx
    call CheckPoint
    sub ax, 11
    push ax
    push bx
    call CheckPoint
    ; ---- Super Mario is 32 high: also test the middle of his body ----
    cmp word [hp], 2
    jne .hero_done
    mov bx, [hero+E_Y]
    add bx, 16                          ; middle of the 32 pixel body
    push ax
    push bx
    call CheckPoint                     ; left side (ax = x + 2)
    add ax, 11
    push ax
    push bx
    call CheckPoint                     ; right side
.hero_done:
    popa
    ret

; CheckPoint - collects a coin or touches the pole at one point
; in: px, py (stack)   out: map, touchflag, flagx   changes: none
CheckPoint:
    push bp
    mov bp, sp
    pusha
    push word [bp+6]
    push word [bp+4]
    call GetTile                        ; ax = tile, bx = map index
    cmp al, T_COIN
    jne .check_pole
    mov byte [map+bx], T_SKY            ; the coin disappears from the map
    mov ax, [bp+6]
    and ax, 0xfff0
    add ax, 8
    push ax                             ; pop-up x: centre of the coin tile
    mov ax, [bp+4]
    and ax, 0xfff0
    push ax                             ; pop-up y: top of the coin tile
    call AddCoin
    jmp .point_done
.check_pole:
    cmp al, T_POLE
    jb .point_done
    mov byte [touchflag], 1             ; flag pole (tile 12 or 13)
    mov ax, [bp+6]
    and ax, 0xfff0
    mov [flagx], ax                     ; x of the pole tile
.point_done:
    popa
    pop bp
    ret 4

; HitBlock - a block is hit from below by Mario's head
; in: px, py (stack)   out: map, score   changes: none
HitBlock:
    push bp
    mov bp, sp
    pusha
    push word [bp+6]
    push word [bp+4]
    call GetTile                        ; ax = tile, bx = map index
    cmp al, T_QMUSH
    je .mushroom_block                  ; mushroom block: code after the exit
    cmp al, T_BRICK
    jne .check_coin_block
    cmp word [hp], 2
    jne .block_done                     ; Small Mario only bumps the brick
    mov byte [map+bx], T_SKY            ; Super Mario breaks it
    call SfxBreak                       ; bonus: brick break sound
    mov ax, [bp+6]
    and ax, 0xfff0
    add ax, 8
    push ax                             ; pop-up x: centre of the brick
    mov ax, [bp+4]
    and ax, 0xfff0
    sub ax, 10
    push ax                             ; pop-up y: just above the brick
    push 50
    call AwardPoints
    jmp .block_done
.check_coin_block:
    cmp al, T_QCOIN
    jne .block_done
    mov byte [map+bx], T_EMPTY
    mov ax, [bp+6]                      ; coin pops out above the block
    and ax, 0xfff0
    mov [popx], ax
    add ax, 8
    push ax                             ; pop-up x: centre of the block
    mov ax, [bp+4]
    and ax, 0xfff0
    sub ax, 16
    mov [popy], ax
    sub ax, 4
    push ax                             ; pop-up y: above the popping coin
    call AddCoin
    mov word [poptime], 10
.block_done:
    popa
    pop bp
    ret 4
.mushroom_block:
    mov byte [map+bx], T_EMPTY
    call SfxItem                        ; bonus: mushroom appears
    mov si, enemies                     ; find a free slot for the mushroom
    mov cx, MAXEN
.find_slot:
    cmp byte [si+E_TYPE], 0
    je .make_mushroom
    add si, ESIZE
    loop .find_slot
    jmp .block_done                     ; table full: no mushroom
.make_mushroom:
    mov di, si                          ; clear the record
    mov cx, ESIZE/2
    xor ax, ax
    rep stosw
    mov byte [si+E_TYPE], EN_MUSH
    mov ax, [bp+6]
    and ax, 0xfff0
    mov [si+E_X], ax
    mov ax, [bp+4]
    and ax, 0xfff0
    sub ax, 16                          ; on top of the block
    mov [si+E_Y], ax
    mov word [si+E_VX], MUSHV
    mov word [si+E_H], 16
    jmp .block_done


; UpdateClock - level clock, blink timer and the popping coin
; in: none   out: gtime, invuln   changes: none
UpdateClock:
    cmp word [invuln], 0
    je .check_pop
    dec word [invuln]
.check_pop:
    cmp word [poptime], 0
    je .count_second
    dec word [poptime]
    sub word [popy], 2                  ; popping coin moves up
.count_second:
    inc word [secticks]
    cmp word [secticks], 30             ; 30 ticks = 1 second
    jb .clock_done
    mov word [secticks], 0
    call CheckHiScore                   ; bonus: save a new record once per second
    dec word [gtime]
    jnz .clock_done
    push DIEV                           ; time is up: Mario dies
    call StartDeath
.clock_done:
    ret

; UpdateCamera - follows Mario after the middle, never moves back
; in: hero   out: camx   changes: none
UpdateCamera:
    push ax
    mov ax, [hero+E_X]
    sub ax, 160                         ; camera that keeps Mario at x 160
    cmp ax, CAM_MAX
    jle .camera_limited
    mov ax, CAM_MAX                     ; end of the level
.camera_limited:
    cmp ax, [camx]
    jle .camera_set                     ; never move the camera to the left
    mov [camx], ax
.camera_set:
    mov ax, [camx]
    cmp [hero+E_X], ax
    jge .camera_done
    mov [hero+E_X], ax                  ; invisible wall at the left edge
    mov word [hero+E_VX], 0
.camera_done:
    pop ax
    ret


; ======================= collision ==============================
; GetTile - tile code at a pixel of the level
; in: px, py (stack)   out: ax = tile code, bx = map index
; changes: ax, bx (both are outputs)
GetTile:
    push bp
    mov bp, sp
    push dx
    mov ax, [bp+4]                      ; py
    cmp ax, MAP_H*16
    jae .outside_sky                    ; above (negative) or below the map: sky
    mov bx, [bp+6]                      ; px
    cmp bx, LEVEL_PX
    jae .outside_wall                   ; outside the level: solid wall
    shr ax, 4                           ; row = py / 16
    shr bx, 4                           ; column = px / 16
    mov dx, ax
    shl ax, 6                           ; row * 64
    shl dx, 2                           ; row * 4
    sub ax, dx                          ; row * 60
    add bx, ax                          ; bx = row * 60 + column
    mov al, [map+bx]
    xor ah, ah
    jmp .tile_done
.outside_sky:
    mov ax, T_SKY
    jmp .tile_done
.outside_wall:
    mov ax, T_GROUND
.tile_done:
    pop dx
    pop bp
    ret 4

; SolidAt - is the tile at a pixel solid (codes 1 to 10)?
; in: px, py (stack)   out: CF = 1 if solid   changes: none
SolidAt:
    push bp
    mov bp, sp
    push ax
    push bx
    push word [bp+6]
    push word [bp+4]
    call GetTile
    dec al                              ; solid codes 1..10 become 0..9
    cmp al, 10                          ; CF = 1 when al < 10 (unsigned)
    pop bx
    pop ax
    pop bp
    ret 4

; MoveX - adds the x speed and stops the entity at walls
; in: entity record (stack)   out: CF = 1 if it hit a wall
; changes: record x, flags only
MoveX:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+4]
    mov ax, [si+E_VX]
    or ax, ax
    jz .no_wall                         ; not moving
    cwd                                 ; dx = 0 or -1 (sign of the speed)
    add [si+E_XF], ax                   ; speed added to fraction + low byte of x
    adc [si+E_X+1], dl                  ; carry and sign go into the high byte
    mov ax, [si+E_X]
    add ax, 13                          ; right side of the hitbox
    cmp word [si+E_VX], 0
    jg .test_side
    sub ax, 11                          ; moving left: left side of the hitbox
.test_side:
    mov bx, [si+E_Y]                    ; test the top of that side
    push ax
    push bx
    call SolidAt
    jc .hit_wall
    mov cx, [si+E_H]
    add bx, cx
    dec bx                              ; bottom of that side
    push ax
    push bx
    call SolidAt
    jc .hit_wall
    shr cx, 1
    sub bx, cx                          ; middle of that side
    push ax
    push bx
    call SolidAt
    jc .hit_wall
.no_wall:
    popa
    pop bp
    clc
    ret 2
.hit_wall:
    and ax, 0xfff0                      ; left edge of the wall tile
    sub ax, 14                          ; moving right: stop left of the wall
    cmp word [si+E_VX], 0
    jg .set_wall_x
    add ax, 28                          ; moving left: stop right of the wall
.set_wall_x:
    mov [si+E_X], ax
    mov byte [si+E_XF], 0
    popa
    pop bp
    stc
    ret 2

; MoveY - gravity, y speed, landing on tiles and head hits
; in: entity record (stack)   out: CF = 1 if the head hit a tile
; changes: record y, speed, on-ground flag, flags only
MoveY:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+4]
    mov ax, [si+E_VY]
    add ax, GRAVITY                     ; gravity every frame
    cmp ax, MAXFALL
    jle .speed_limited
    mov ax, MAXFALL                     ; limit of the fall speed
.speed_limited:
    mov [si+E_VY], ax
    cwd
    add [si+E_YF], ax
    adc [si+E_Y+1], dl
    mov byte [si+E_GND], 0
    mov bx, [si+E_Y]
    mov cx, [si+E_X]
    add cx, 2                           ; left side of the hitbox
    cmp word [si+E_VY], 0
    jl .rising
    add bx, [si+E_H]                    ; falling: row just under the feet
    push cx
    push bx
    call SolidAt
    jc .land
    add cx, 11                          ; right side of the hitbox
    push cx
    push bx
    call SolidAt
    jnc .move_done
.land:
    and bx, 0xfff0
    sub bx, [si+E_H]                    ; stand on top of the tile
    mov [si+E_Y], bx
    mov byte [si+E_YF], 0
    mov word [si+E_VY], 0
    mov byte [si+E_GND], 1
    jmp .move_done
.rising:
    push cx                             ; rising: row at the head
    push bx
    call SolidAt
    jc .hit_head
    add cx, 11
    push cx
    push bx
    call SolidAt
    jnc .move_done
.hit_head:
    and bx, 0xfff0
    add bx, 16                          ; just under the tile
    mov [si+E_Y], bx
    mov byte [si+E_YF], 0
    mov word [si+E_VY], 0
    popa
    pop bp
    stc
    ret 2
.move_done:
    popa
    pop bp
    clc
    ret 2

; ======================= score ==================================
; AddScore - adds points to the 32-bit score, limit 999999
; in: points (stack)   out: scorelo, scorehi   changes: none
AddScore:
    push bp
    mov bp, sp
    push ax
    mov ax, [bp+4]
    add [scorelo], ax
    adc word [scorehi], 0               ; carry goes into the high word
    cmp word [scorehi], 0x000f          ; 999999 = 0x000F423F
    jb .score_done
    ja .clamp_score
    cmp word [scorelo], 0x423f
    jbe .score_done
.clamp_score:
    mov word [scorehi], 0x000f
    mov word [scorelo], 0x423f
.score_done:
    pop ax
    pop bp
    ret 2

; AddCoin - coin: +200 points, 100 coins give an extra life
; in: world x of the centre, y of the top for the "200" pop-up (stack)
; out: score, coins, lives, popups   changes: none
AddCoin:
    push bp
    mov bp, sp
    call SfxCoin                        ; bonus: coin sound
    push word [bp+6]
    push word [bp+4]
    push 200
    call AwardPoints                    ; +200 and the floating "200"
    inc word [coins]
    cmp word [coins], 100
    jb .coin_done
    mov word [coins], 0
    call AddLife
.coin_done:
    pop bp
    ret 4

; AddLife - one extra life, never more than 99
; in: none   out: lives   changes: none
AddLife:
    cmp word [lives], 99
    jae .life_done
    inc word [lives]
    call SfxOneUp                       ; bonus: extra life sound
    push ax
    mov ax, [hero+E_X]
    add ax, 8
    push ax                             ; floating "1UP" above Mario
    mov ax, [hero+E_Y]
    sub ax, 10
    push ax
    push 0                              ; 0 = show the text 1UP
    call ScorePopup
    pop ax
.life_done:
    ret

; StompPoints - points of the stomp chain (11th stomp = 1-UP)
; in: the stomped enemy record (stack), chain   out: score, chain, popups
; changes: none. The points float up from the enemy's head.
StompPoints:
    push bp
    mov bp, sp
    call SfxStomp                       ; bonus: stomp sound
    push bx
    mov bx, [chain]
    cmp bx, 10
    jb .chain_points
    call AddLife
    jmp .chain_done
.chain_points:
    shl bx, 1                           ; word table
    push word [bp+4]                    ; the enemy record
    push word [chainpts+bx]
    call AwardAtEntity
.chain_done:
    inc word [chain]
    pop bx
    pop bp
    ret 2


