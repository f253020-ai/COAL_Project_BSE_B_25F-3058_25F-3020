; ================================================================
;  MODULE 6 - SAVED HIGH SCORE (BONUS)
;  The best score is kept in the file HISCORE.DAT (4 bytes: low word,
;  then high word) in the folder the game is started from. It is read
;  once at start-up and written again only when a new record is made.
;  The file is accessed with DOS services only (INT 21h).
; ================================================================

; ======================= high score variables ===================
hilo      dw 0                  ; best score so far: low word
hihi      dw 0                  ;                    high word (keep after hilo!)
newhi     db 0                  ; 1 = the last game made a new record
hiname    db 'HISCORE.DAT', 0   ; file name (ends with 0 for DOS)

s_hiscore db 'HI-SCORE', 0
s_newhi   db 'NEW HI-SCORE!', 0

; ======================= high score routines ====================
; LoadHiScore - reads the saved best score (if the file exists)
; in: file HISCORE.DAT   out: hilo, hihi   changes: none
; If the file is missing, too short or has a silly value, the best
; score simply stays 0.
LoadHiScore:
    pusha
    mov ax, 0x3d00                      ; DOS: open file, read only
    mov dx, hiname
    int 0x21
    jc .load_done                       ; no file yet: best score stays 0
    mov bx, ax                          ; bx = file handle
    mov ah, 0x3f                        ; DOS: read from file
    mov cx, 4                           ; 4 bytes = hilo and hihi
    mov dx, hilo
    int 0x21
    jc .bad_data
    cmp ax, 4
    jne .bad_data                       ; file shorter than 4 bytes
    mov ah, 0x3e                        ; DOS: close file
    int 0x21
    cmp word [hihi], 0x000f             ; the game never saves more than 999999
    jb .load_done
    ja .reset_score
    cmp word [hilo], 0x423f
    jbe .load_done
.reset_score:
    mov word [hilo], 0
    mov word [hihi], 0
    jmp .load_done
.bad_data:
    mov ah, 0x3e                        ; close the file, then forget the data
    int 0x21
    jmp .reset_score
.load_done:
    popa
    ret

; SaveHiScore - writes the best score to HISCORE.DAT
; in: hilo, hihi   out: file HISCORE.DAT   changes: none
SaveHiScore:
    pusha
    mov ah, 0x3c                        ; DOS: create (or empty) a file
    xor cx, cx                          ; normal file attributes
    mov dx, hiname
    int 0x21
    jc .save_done                       ; disk problem: just skip saving
    mov bx, ax                          ; bx = file handle
    mov ah, 0x40                        ; DOS: write to file
    mov cx, 4
    mov dx, hilo
    int 0x21
    mov ah, 0x3e                        ; DOS: close file
    int 0x21
.save_done:
    popa
    ret

; CheckHiScore - if the score beats the best score, remember and save it
; in: scorelo, scorehi, hilo, hihi   out: hilo, hihi, newhi   changes: none
; It is safe to call this as often as needed (every second, on every lost
; life, on ESC and on exit): the file is only written when the score is
; higher than the best score, so the record survives even if DOSBox is closed
; in the middle of a game. newhi stays 1 for the rest of the game once a
; record was made (NewGameHook clears it when a new game starts).
CheckHiScore:
    push ax
    mov ax, [scorehi]
    cmp ax, [hihi]
    jb .check_done                      ; high word smaller: no record
    ja .new_record                      ; high word bigger: record
    mov ax, [scorelo]                   ; same high word: compare low words
    cmp ax, [hilo]
    jbe .check_done
.new_record:
    mov ax, [scorelo]
    mov [hilo], ax
    mov ax, [scorehi]
    mov [hihi], ax
    mov byte [newhi], 1
    call SaveHiScore
.check_done:
    pop ax
    ret

; HiScoreOnDeath - called when a life is lost: the best score is checked
; and saved every time; only the LAST life (lives = 0) ends the game, so
; only then the game over tune is played.
; in: lives   out: newhi, speaker   changes: none
HiScoreOnDeath:
    call CheckHiScore                   ; save the record after EVERY lost life
    cmp word [lives], 0
    jne .death_done
    call SfxGameOver
.death_done:
    ret

; NewGameHook - sound for starting a new game, and forget "new record"
; in: none   out: newhi, speaker   changes: none
NewGameHook:
    mov byte [newhi], 0
    call SfxStart
    ret

; DrawHiScore - "HI-SCORE 000000" line (or "NEW HI-SCORE!" in green)
; in: label x, y, number x, colour, allow-new-label flag (stack)
; out: frame buffer   changes: none
DrawHiScore:
    push bp
    mov bp, sp
    pusha
    mov ax, [bp+6]                      ; label colour
    mov bx, s_hiscore                   ; normal label text
    cmp word [bp+4], 0
    je .draw_label                      ; this screen never says NEW
    cmp byte [newhi], 0
    je .draw_label
    mov ax, LGREEN                      ; record made: green "NEW HI-SCORE!"
    mov bx, s_newhi
.draw_label:
    push word [bp+12]                   ; x
    push word [bp+10]                   ; y
    push ax
    push bx
    call DrawString
    push word [bp+8]                    ; x of the number
    push word [bp+10]                   ; y
    push word [bp+6]                    ; colour
    push word [hihi]
    push word [hilo]
    push 6                              ; 6 digits
    call DrawNumber
    popa
    pop bp
    ret 10
