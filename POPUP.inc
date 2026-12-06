; ================================================================
;  MODULE 7 - FLOATING SCORE POP-UPS (BONUS)
;  Whenever Mario earns points, the number appears at the place of the
;  event (above a coin, an enemy, a block, the flag pole), floats up
;  one pixel per frame, blinks for a moment and then disappears.
;  A 1-UP is shown as the text "1UP" in green.
;
;  The pop-ups live in a small table of fixed-size records (like the
;  enemy table): world x of the centre, y of the top, points, frames left.
;  A record with frames left = 0 is a free slot.
; ================================================================

s_1up     db '1UP', 0

; ScorePopup - starts a floating number (only the picture, no score)
; in: world x of the centre, y of the top, points (stack); 0 points = "1UP"
; out: popups table   changes: none
; If all 8 slots are busy the pop-up is simply skipped (the score is
; still added by the caller).
ScorePopup:
    push bp
    mov bp, sp
    pusha
    mov si, popups
    mov cx, MAXPOP
.find_free:
    cmp word [si+P_TIM], 0
    je .fill_slot                       ; free slot found
    add si, PSIZE
    loop .find_free
    jmp .popup_done                     ; table full: no pop-up
.fill_slot:
    mov ax, [bp+8]                      ; x
    mov [si+P_X], ax
    mov ax, [bp+6]                      ; y
    mov [si+P_Y], ax
    mov ax, [bp+4]                      ; points
    mov [si+P_VAL], ax
    mov word [si+P_TIM], POP_TIME       ; life of the pop-up in frames
.popup_done:
    popa
    pop bp
    ret 6

; AwardPoints - adds points to the score AND shows them at a place
; in: world x of the centre, y of the top, points (stack)
; out: score, popups table   changes: none
AwardPoints:
    push bp
    mov bp, sp
    push word [bp+8]
    push word [bp+6]
    push word [bp+4]
    call ScorePopup
    push word [bp+4]
    call AddScore
    pop bp
    ret 6

; AwardAtEntity - adds points and shows them above an enemy / mushroom
; in: entity record, points (stack)   out: score, popups table
; changes: none
AwardAtEntity:
    push bp
    mov bp, sp
    push ax
    push si
    mov si, [bp+6]                      ; the record
    mov ax, [si+E_X]
    add ax, 8                           ; centre of the 16 pixel sprite
    push ax
    mov ax, [si+E_Y]
    sub ax, 10                          ; just above its head
    push ax
    push word [bp+4]
    call AwardPoints
    pop si
    pop ax
    pop bp
    ret 4

; UpdatePopups - every frame: the numbers rise by 1 pixel and age
; in: popups, state   out: popups   changes: none
; Frozen while the game is paused.
UpdatePopups:
    pusha
    cmp word [state], ST_PAUSE
    je .update_done
    mov si, popups
    mov cx, MAXPOP
.update_next:
    cmp word [si+P_TIM], 0
    je .update_skip                     ; free slot
    dec word [si+P_TIM]                 ; one frame older (0 = gone)
    dec word [si+P_Y]                   ; floats up
.update_skip:
    add si, PSIZE
    loop .update_next
.update_done:
    popa
    ret

; DrawPopupText - the number (or "1UP" when the value is 0) at x, y
; in: x, y, colour, value (stack)   out: frame buffer   changes: none
DrawPopupText:
    push bp
    mov bp, sp
    pusha
    cmp word [bp+4], 0
    jne .draw_number
    push word [bp+10]                   ; x
    push word [bp+8]                    ; y
    push word [bp+6]                    ; colour
    push s_1up
    call DrawString
    jmp .text_done
.draw_number:
    push word [bp+4]
    call CountDigits                    ; ax = number of digits
    push word [bp+10]                   ; x
    push word [bp+8]                    ; y
    push word [bp+6]                    ; colour
    push 0                              ; high word
    push word [bp+4]                    ; low word
    push ax                             ; digits
    call DrawNumber
.text_done:
    popa
    pop bp
    ret 8

; DrawPopups - draws every live pop-up (black shadow, then the text)
; in: popups, camx   out: frame buffer   changes: none
; In its last 10 frames a pop-up blinks, then it is gone.
DrawPopups:
    pusha
    mov si, popups
    mov cx, MAXPOP
.draw_next:
    cmp word [si+P_TIM], 0
    je .draw_skip                       ; free slot
    cmp word [si+P_TIM], 10
    jae .draw_visible
    test word [si+P_TIM], 2
    jnz .draw_skip                      ; blink off
.draw_visible:
    mov dx, 24                          ; width of "1UP" (3 characters)
    mov bx, [si+P_VAL]
    or bx, bx
    jz .have_width
    push bx
    call CountDigits                    ; ax = digits
    mov dx, ax
    shl dx, 3                           ; width = digits * 8
.have_width:
    mov di, [si+P_X]
    sub di, [camx]                      ; screen x of the centre
    mov ax, dx
    shr ax, 1
    sub di, ax                          ; di = left edge on the screen
    cmp di, 0
    jl .draw_skip                       ; partly off the left side
    mov ax, di
    add ax, dx
    cmp ax, 320
    jg .draw_skip                       ; partly off the right side
    mov ax, [si+P_Y]
    cmp ax, 0
    jl .draw_skip                       ; above the screen
    cmp ax, 183
    jg .draw_skip                       ; below the play area
    mov ax, di                          ; black shadow, 1 pixel right and down
    inc ax
    push ax
    mov ax, [si+P_Y]
    inc ax
    push ax
    push BLACK
    push word [si+P_VAL]
    call DrawPopupText
    mov ax, WHITE                       ; points are white, 1UP is green
    cmp word [si+P_VAL], 0
    jne .set_colour
    mov ax, LGREEN
.set_colour:
    push di
    push word [si+P_Y]
    push ax
    push word [si+P_VAL]
    call DrawPopupText
.draw_skip:
    add si, PSIZE
    loop .draw_next
    popa
    ret
