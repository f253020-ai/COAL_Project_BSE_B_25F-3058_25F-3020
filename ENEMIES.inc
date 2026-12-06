; ================================================================
;  MODULE 4 - ENEMIES AND GAME RULES
;  Written by: Member 2 - Tuba Fatima (25F-3058)
;  Manual modules: 10 (entities), 11, 13, 15 (death and win)
;  Contains: Goomba, Koopa, shell, mushroom, stomp/hurt rules, death, win
; ================================================================

; HeroVsEnemies - tests Mario against every record of the table
; in: hero, enemies, oldy   out: game variables   changes: none
HeroVsEnemies:
    pusha
    mov ax, [hero+E_VY]                 ; speed before any bounce of this frame
    mov bx, [oldy]                      ; Mario's y before he moved this frame
    mov si, enemies
    mov cx, MAXEN
.next_record:
    push si                             ; record
    push ax                             ; Mario's y speed
    push bx                             ; Mario's old y
    call HeroVsOne
    push si                             ; bonus: was this shell just kicked?
    call KickSoundCheck
    add si, ESIZE
    loop .next_record
    popa
    ret

; HeroVsOne - stomp, kick, damage or mushroom for one record
; in: record, Mario's y speed, Mario's old y (stack)
; out: game variables   changes: none
HeroVsOne:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+8]                      ; the record
    mov al, [si+E_TYPE]
    cmp al, EN_FLAT
    je .finish                          ; flat Goomba cannot be touched
    or al, al
    jz .finish                          ; empty slot
    test al, 0x80
    jnz .finish                         ; still waiting
    push hero
    push si
    call Overlap
    jc .check_mushroom
.finish:
    popa
    pop bp
    ret 6
.check_mushroom:
    cmp al, EN_MUSH
    jne .check_stomp
    mov byte [si+E_TYPE], 0             ; mushroom: +1000, Small becomes Super
    call SfxPower                       ; bonus: power-up sound
    push si
    push 1000
    call AwardAtEntity                  ; +1000 floats up from the mushroom
    cmp word [hp], 2
    je .finish
    mov word [hp], 2
    mov word [hero+E_H], 32
    sub word [hero+E_Y], 16             ; feet stay at the same place
    jmp .finish
.check_stomp:
    cmp word [bp+6], 0                  ; stomp test: Mario falling, and his
    jle .side_contact                   ; feet were above the upper half of the
    mov ax, [bp+4]                      ; enemy in the previous frame
    add ax, [hero+E_H]
    mov dx, [si+E_Y]
    add dx, 8
    cmp ax, dx
    jg .side_contact
    cmp byte [si+E_TYPE], EN_SHELL
    jne .check_goomba
    cmp word [si+E_VX], 0
    je .kick_shell                      ; stomping a still shell kicks it
    mov word [si+E_VX], 0               ; stomping a sliding shell stops it
    mov word [si+E_TIM], KICK_TIME      ; grace: it must not be kicked while Mario bounces
    jmp .stomp_points
.check_goomba:
    cmp byte [si+E_TYPE], EN_GOOMBA
    jne .koopa_to_shell
    mov byte [si+E_TYPE], EN_FLAT
    mov word [si+E_TIM], 30             ; flat for 1 second
    jmp .stomp_points
.koopa_to_shell:
    mov byte [si+E_TYPE], EN_SHELL      ; Koopa goes into its shell
    mov word [si+E_VX], 0
    mov word [si+E_TIM], KICK_TIME      ; grace: the shell stays still while Mario bounces
.stomp_points:
    push si                             ; the stomped enemy
    call StompPoints
    mov ax, BOUNCE
    cmp byte [keys+K_SPACE], 0
    je .set_bounce
    mov ax, JUMPV                       ; jump key held: higher bounce
.set_bounce:
    mov [hero+E_VY], ax
    jmp .finish
.kick_shell:
    push si
    push 400
    call AwardAtEntity                  ; +400 floats up from the shell
    mov word [si+E_TIM], KICK_TIME      ; shell ignores Mario for 8 frames
    mov ax, SHELLV
    mov bx, [hero+E_X]
    cmp bx, [si+E_X]
    jle .set_shell_speed                ; Mario on the left: slide right
    neg ax
.set_shell_speed:
    mov [si+E_VX], ax
    jmp .finish
.side_contact:
    cmp byte [si+E_TYPE], EN_SHELL
    jne .check_invuln
    cmp word [si+E_TIM], 0
    jne .side_done                      ; just kicked: no damage
    cmp word [si+E_VX], 0
    je .kick_shell                      ; touching a still shell kicks it
.check_invuln:
    cmp word [invuln], 0
    jne .side_done                      ; blinking: no damage
    call HurtMario
.side_done:
    jmp .finish

; HurtMario - Super becomes Small and blinks, Small Mario dies
; in: hp   out: hp, state   changes: none
HurtMario:
    pusha
    cmp word [state], ST_PLAY
    jne .hurt_done                      ; already dying
    cmp word [hp], 2
    jne .small_dies
    mov word [hp], 1
    mov word [hero+E_H], 16
    add word [hero+E_Y], 16             ; feet stay at the same place
    mov word [invuln], INV_TIME
    call SfxHurt                        ; bonus: hurt sound
    jmp .hurt_done
.small_dies:
    push DIEV
    call StartDeath
.hurt_done:
    popa
    ret

; StartDeath - freezes the game and starts the death animation
; in: y speed of the hop (stack)   out: state   changes: none
StartDeath:
    push bp
    mov bp, sp
    push ax
    mov ax, [bp+4]
    mov [hero+E_VY], ax
    mov word [hero+E_VX], 0
    mov byte [hero+E_GND], 0            ; jumping pose
    mov word [invuln], 0
    mov word [timer], 50                ; about 1.5 seconds
    call SfxDeath                       ; bonus: death sound
    mov word [state], ST_DYING
    pop ax
    pop bp
    ret 2

; StartWin - flag points by the height of Mario's feet
; in: hero, flagx   out: score, state   changes: none
StartWin:
    pusha
    mov bx, [hero+E_Y]
    add bx, [hero+E_H]
    dec bx                              ; bottom edge of Mario
    sar bx, 4                           ; map row of the feet
    cmp bx, 9
    jle .row_ok
    mov bx, 9
.row_ok:
    shl bx, 1
    mov ax, [flagx]
    add ax, 24
    push ax                             ; pop-up x: right of the pole
    mov ax, [hero+E_Y]
    sub ax, 10
    push ax                             ; pop-up y: above Mario's head
    push word [flagpts+bx]
    call AwardPoints                    ; flag points float up beside the pole
    mov ax, [flagx]
    sub ax, 6                           ; Mario holds the pole
    mov [hero+E_X], ax
    mov word [hero+E_VX], 0
    mov word [timer], 30                ; 1 second walking into the castle
    mov word [state], ST_WIN
    call SfxFlag                        ; bonus: flag pole fanfare
    popa
    ret


; ======================= enemies ================================
; UpdateEnemies - updates every record of the enemy table
; in: enemies   out: enemies   changes: none
UpdateEnemies:
    pusha
    mov si, enemies
    mov cx, MAXEN
.update_next:
    push si
    call UpdateEnemy
    add si, ESIZE                       ; next record
    loop .update_next
    popa
    ret

; UpdateEnemy - moves one Goomba, Koopa, shell or mushroom
; in: record (stack)   out: record   changes: none
UpdateEnemy:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+4]
    mov al, [si+E_TYPE]
    or al, al
    jz .enemy_done                      ; empty slot
    test al, 0x80
    jz .awake
    mov ax, [camx]                      ; waiting: start walking when within
    add ax, 320+16                      ; one tile of the screen
    cmp [si+E_X], ax
    jg .enemy_done
    and byte [si+E_TYPE], 0x7f          ; clear the waiting bit
.awake:
    mov al, [si+E_TYPE]
    cmp al, EN_FLAT
    jne .walking
    dec word [si+E_TIM]                 ; flat Goomba disappears after 1 s
    jnz .enemy_done
    mov byte [si+E_TYPE], 0
    jmp .enemy_done
.walking:
    cmp word [si+E_TIM], 0              ; shell kick grace frames
    je .check_edge
    dec word [si+E_TIM]
.check_edge:
    cmp al, EN_KOOPA                    ; Koopa turns around at platform edges
    jne .move_enemy
    cmp byte [si+E_GND], 0
    je .move_enemy
    mov ax, [si+E_X]
    add ax, 15                          ; ground just ahead of the front foot
    cmp word [si+E_VX], 0
    jg .edge_ahead
    sub ax, 15
.edge_ahead:
    mov bx, [si+E_Y]
    add bx, 16
    push ax
    push bx
    call SolidAt
    jc .move_enemy
    neg word [si+E_VX]                  ; no ground ahead: turn around
.move_enemy:
    push si
    call MoveX
    jnc .move_enemy_y
    neg word [si+E_VX]                  ; wall: turn around
.move_enemy_y:
    push si
    call MoveY
    push si
    call EnemyContacts
    cmp word [si+E_Y], 200              ; fell below the map: remove
    jge .remove
    mov ax, [camx]
    sub ax, 48
    cmp [si+E_X], ax                    ; far left of the screen: remove
    jg .enemy_done
.remove:
    mov byte [si+E_TYPE], 0
.enemy_done:
    popa
    pop bp
    ret 2

; EnemyContacts - walkers turn at each other, a sliding shell kills
; in: entity record (stack)   out: enemies, score   changes: none
EnemyContacts:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+4]
    mov al, [si+E_TYPE]
    cmp al, EN_SHELL
    jne .check_walker
    cmp word [si+E_VX], 0
    je .contacts_done                   ; a still shell does nothing
    jmp .test_all
.check_walker:
    cmp al, EN_KOOPA
    ja .contacts_done                   ; only Goomba (1) and Koopa (2) walk
.test_all:
    mov di, enemies
    mov cx, MAXEN
.next_other:
    cmp di, si
    je .skip_other                      ; do not test against itself
    mov al, [di+E_TYPE]
    cmp al, EN_GOOMBA
    je .test_overlap
    cmp al, EN_KOOPA
    jne .skip_other
.test_overlap:
    push si
    push di
    call Overlap
    jnc .skip_other
    cmp byte [si+E_TYPE], EN_SHELL
    jne .turn_away
    mov byte [di+E_TYPE], 0             ; the shell knocks the enemy out
    call SfxShellKill                   ; bonus: shell kill sound
    push di                             ; the enemy that was hit
    push 500
    call AwardAtEntity                  ; +500 floats up from it
    jmp .skip_other
.turn_away:
    mov ax, [si+E_VX]                   ; walk away from the other enemy
    or ax, ax
    jns .speed_positive
    neg ax                              ; ax = speed without sign
.speed_positive:
    mov bx, [si+E_X]
    cmp bx, [di+E_X]
    jge .set_direction                  ; we are on the right: go right
    neg ax
.set_direction:
    mov [si+E_VX], ax
.skip_other:
    add di, ESIZE
    loop .next_other
.contacts_done:
    popa
    pop bp
    ret 2

; Overlap - rectangle test between two entity hitboxes (12 wide)
; in: record A, record B (stack)   out: CF = 1 if they overlap
; changes: flags only
Overlap:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+6]                      ; record A
    mov di, [bp+4]                      ; record B
    mov ax, [si+E_X]
    sub ax, [di+E_X]
    jns .x_distance
    neg ax                              ; ax = distance between the x values
.x_distance:
    cmp ax, 12
    jge .no_overlap                     ; too far apart left/right
    mov ax, [si+E_Y]
    mov bx, [di+E_Y]
    mov dx, bx
    add dx, [di+E_H]
    cmp ax, dx
    jge .no_overlap                     ; A is below B
    add ax, [si+E_H]
    cmp bx, ax
    jge .no_overlap                     ; B is below A
    popa
    pop bp
    stc
    ret 4
.no_overlap:
    popa
    pop bp
    clc
    ret 4


