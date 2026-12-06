; ================================================================
;  MODULE 5 - SOUND EFFECTS (BONUS)
;  Plays short sound effects on the PC speaker (no sound card needed).
;  The speaker is driven by timer channel 2 (port 42h) and switched
;  on/off with bits 0 and 1 of port 61h. The game clock uses timer
;  channel 0, so the two never disturb each other.
;
;  How it works:
;   - A sound effect is a list of notes: frequency (Hz), length (ticks).
;     A frequency of 0 ends the list. 30 ticks = 1 second.
;   - PlaySfx(id) starts a sound effect and plays its first note.
;   - SoundTick is called once per frame from the main loop. It counts
;     the length of the note down and starts the next note when needed.
; ================================================================

; sound effect numbers (position in sfxtab)
SFX_JUMP      equ 0
SFX_COIN      equ 1
SFX_STOMP     equ 2
SFX_KICK      equ 3
SFX_SHELLKILL equ 4
SFX_BREAK     equ 5
SFX_BUMP      equ 6
SFX_ITEM      equ 7
SFX_POWER     equ 8
SFX_HURT      equ 9
SFX_DEATH     equ 10
SFX_ONEUP     equ 11
SFX_FLAG      equ 12
SFX_GAMEOVER  equ 13
SFX_MENU      equ 14
SFX_START     equ 15

; ======================= sound variables ========================
sndptr    dw 0                  ; address of the next note (0 = silent)
sndtimer  dw 0                  ; ticks left of the note now playing

; ======================= sound data =============================
; each note = frequency in Hz, length in ticks. 0 ends the effect.
snd_jump      dw 400, 2, 600, 2, 800, 2, 0
snd_coin      dw 988, 2, 1319, 6, 0
snd_stomp     dw 220, 2, 160, 3, 0
snd_kick      dw 330, 2, 440, 3, 0
snd_shellkill dw 600, 2, 800, 2, 1000, 3, 0
snd_break     dw 180, 2, 120, 2, 90, 3, 0
snd_bump      dw 130, 3, 0
snd_item      dw 523, 2, 659, 2, 784, 2, 1047, 3, 0
snd_power     dw 523, 2, 659, 2, 784, 2, 1047, 2, 784, 2, 1047, 2, 1319, 5, 0
snd_hurt      dw 400, 3, 300, 3, 200, 5, 0
snd_death     dw 494, 4, 466, 4, 440, 4, 415, 4, 392, 4, 370, 4, 330, 8, 0
snd_oneup     dw 659, 3, 784, 3, 1319, 3, 1047, 3, 1175, 3, 1568, 6, 0
snd_flag      dw 392, 4, 523, 4, 659, 4, 784, 4, 1047, 6, 784, 3, 1047, 9, 0
snd_gameover  dw 330, 8, 262, 8, 196, 14, 0
snd_menu      dw 880, 2, 0
snd_start     dw 523, 2, 784, 3, 1047, 5, 0

; table of effects, indexed by the SFX_ numbers above
sfxtab    dw snd_jump, snd_coin, snd_stomp, snd_kick
          dw snd_shellkill, snd_break, snd_bump, snd_item
          dw snd_power, snd_hurt, snd_death, snd_oneup
          dw snd_flag, snd_gameover, snd_menu, snd_start

; ======================= sound routines =========================
; SoundOff - switches the speaker off
; in: none   out: port 61h   changes: none
SoundOff:
    push ax
    in al, 0x61
    and al, 0xfc                        ; clear bit 0 (gate) and bit 1 (speaker)
    out 0x61, al
    pop ax
    ret

; NextNote - starts the note that sndptr points to, or ends the effect
; in: sndptr   out: speaker, sndtimer, sndptr   changes: none
NextNote:
    push ax
    push bx
    push cx
    push dx
    mov bx, [sndptr]
    mov cx, [bx]                        ; cx = frequency in Hz
    jcxz .effect_end                    ; 0 = end of this effect
    mov ax, [bx+2]
    mov [sndtimer], ax                  ; length of this note in ticks
    add word [sndptr], 4                ; next note = 2 words further
    mov dx, 0x0012                      ; dx:ax = 1193182 (timer clock in Hz)
    mov ax, 0x34de
    div cx                              ; ax = timer divisor for this note
    mov bx, ax
    mov al, 0xb6                        ; channel 2, low then high byte, square wave
    out 0x43, al
    mov al, bl
    out 0x42, al                        ; low byte of the divisor
    mov al, bh
    out 0x42, al                        ; high byte of the divisor
    in al, 0x61
    or al, 3                            ; switch the speaker on
    out 0x61, al
    jmp .note_done
.effect_end:
    mov word [sndptr], 0                ; nothing left to play
    call SoundOff
.note_done:
    pop dx
    pop cx
    pop bx
    pop ax
    ret

; PlaySfx - starts a sound effect (a new one replaces the old one)
; in: effect number (stack)   out: speaker   changes: none
PlaySfx:
    push bp
    mov bp, sp
    push bx
    mov bx, [bp+4]                      ; effect number
    shl bx, 1                           ; word table
    mov bx, [sfxtab+bx]                 ; address of the first note
    mov [sndptr], bx
    call NextNote                       ; play the first note now
    pop bx
    pop bp
    ret 2

; SoundTick - once per frame: counts the note down, then plays the next
; in: sndptr, sndtimer   out: speaker   changes: none
SoundTick:
    cmp word [sndptr], 0
    je .tick_done                       ; silent
    dec word [sndtimer]
    jnz .tick_done                      ; note not finished yet
    call NextNote
.tick_done:
    ret

; KickSoundCheck - plays the kick sound if this record is a shell that
; was kicked in this frame (a kicked shell has timer = KICK_TIME and
; is sliding, speed not 0)
; in: enemy record (stack)   out: speaker   changes: none
KickSoundCheck:
    push bp
    mov bp, sp
    push si
    mov si, [bp+4]
    cmp byte [si+E_TYPE], EN_SHELL
    jne .kick_check_done
    cmp word [si+E_TIM], KICK_TIME
    jne .kick_check_done
    cmp word [si+E_VX], 0
    je .kick_check_done
    call SfxKick
.kick_check_done:
    pop si
    pop bp
    ret 2

; one small procedure per effect, so the game code needs only one
; line ("call SfxCoin") where the event happens.
; in: none   out: speaker   changes: none
%macro SFXPROC 2
%1:
    push %2
    call PlaySfx
    ret
%endmacro

SFXPROC SfxJump, SFX_JUMP
SFXPROC SfxCoin, SFX_COIN
SFXPROC SfxStomp, SFX_STOMP
SFXPROC SfxKick, SFX_KICK
SFXPROC SfxShellKill, SFX_SHELLKILL
SFXPROC SfxBreak, SFX_BREAK
SFXPROC SfxBump, SFX_BUMP
SFXPROC SfxItem, SFX_ITEM
SFXPROC SfxPower, SFX_POWER
SFXPROC SfxHurt, SFX_HURT
SFXPROC SfxDeath, SFX_DEATH
SFXPROC SfxOneUp, SFX_ONEUP
SFXPROC SfxFlag, SFX_FLAG
SFXPROC SfxGameOver, SFX_GAMEOVER
SFXPROC SfxMenu, SFX_MENU
SFXPROC SfxStart, SFX_START
