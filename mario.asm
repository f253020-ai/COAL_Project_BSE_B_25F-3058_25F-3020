; ================================================================
;  SUPER MARIO ENGINE
;  EL2003 Computer Organization and Assembly Language
;  Semester Project - Fall 2026
;
;  Team:  Member 1 - Sidra Noureen (25F-3020)
;         Member 2 - Tuba Fatima   (25F-3058)
;
;  A 16-bit x86 real mode game (.COM file) for DOSBox.
;  Build:  nasm src/mario.asm -I src/ -o MARIO.COM    (or build.bat)
;  Run:    MARIO.COM                                  (or run.bat)
;
;  Files:  mario.asm            constants, data tables, sprites, level map
;          module1_core.inc     Member 1: start-up, interrupts, game states
;          module2_graphics.inc Member 2: frame buffer, sprites, text, HUD
;          module3_hero.inc     Member 1: Mario, collision, camera, score
;          module4_enemies.inc  Member 2: enemies, shells, rules, death, win
;          SOUND.inc            bonus: sound effects
;          HISCORE.inc          bonus: saved high score (HISCORE.DAT)
;          POPUP.inc            bonus: floating score pop-ups
; ================================================================
[org 0x0100]

    jmp start

; ======================= constants ==============================
MAP_W     equ 60                ; level width in tiles
MAP_H     equ 12                ; level height in tiles (row 0 = HUD)
LEVEL_PX  equ MAP_W*16          ; level width in pixels (960)
CAM_MAX   equ LEVEL_PX-320      ; last camera position (640)

; colours: every colour index is a letter, set up in paltab
SKY       equ 'C'
BLACK     equ 'K'
WHITE     equ 'W'
YELLOW    equ 'Y'
RED       equ 'R'
GREY      equ 'D'
NAVY      equ 'N'              ; dark blue (Level Complete screen)
LGREEN    equ 'l'               ; light green text

; tile codes (position of the map letter in tilechars)
T_SKY     equ 0
T_GROUND  equ 1
T_BRICK   equ 2
T_QCOIN   equ 3                 ; "?" block with a coin
T_QMUSH   equ 4                 ; "?" block with a mushroom
T_EMPTY   equ 5
T_COIN    equ 11
T_POLE    equ 12                ; 12 and 13 are both flag pole tiles

; entity record (16 bytes) used by Mario, enemies and mushrooms
E_TYPE    equ 0                 ; byte: 0 = empty, bit 7 = waiting
E_GND     equ 1                 ; byte: 1 = standing on solid ground
E_XF      equ 2                 ; byte: fraction of x
E_X       equ 3                 ; word: x in whole pixels (world)
E_YF      equ 5                 ; byte: fraction of y
E_Y       equ 6                 ; word: y of the top in whole pixels
E_VX      equ 8                 ; word: x speed, 8.8 fixed point
E_VY      equ 10                ; word: y speed, 8.8 fixed point
E_TIM     equ 12                ; word: timer
E_H       equ 14                ; word: height in pixels
ESIZE     equ 16
MAXEN     equ 8                 ; size of the enemy table

EN_GOOMBA equ 1
EN_KOOPA  equ 2
EN_SHELL  equ 3
EN_FLAT   equ 4                 ; stomped Goomba
EN_MUSH   equ 5

; physics, 8.8 fixed point, 30 frames per second (Appendix A.5)
ACCEL     equ 0x0020
FRICTION  equ 0x0010
MAXWALK   equ 0x0180
MAXRUN    equ 0x0280
GRAVITY   equ 0x0040
MAXFALL   equ 0x0400
JUMPV     equ -0x0580
JUMPCUT   equ -0x0200
BOUNCE    equ -0x0300
DIEV      equ -0x0500           ; death hop (about 48 pixels high)
GOOMBAV   equ -0x0080
KOOPAV    equ -0x00c0
SHELLV    equ 0x0300
MUSHV     equ 0x0100

TIMER_DIV equ 39773             ; 1193182 / 30 = 30 timer ticks per second
INV_TIME  equ 60                ; 2 seconds of blinking
KICK_TIME equ 8                 ; frames a shell ignores Mario after a kick or stomp

; floating score pop-up record (8 bytes), see POPUP.inc
P_X       equ 0                 ; word: world x of the centre of the number
P_Y       equ 2                 ; word: y of the top of the number (screen)
P_VAL     equ 4                 ; word: points (0 = show "1UP")
P_TIM     equ 6                 ; word: frames left (0 = free slot)
PSIZE     equ 8
MAXPOP    equ 8                 ; size of the pop-up table
POP_TIME  equ 45                ; life of a pop-up: 1.5 seconds

; game states
ST_TITLE  equ 0
ST_PLAY   equ 1
ST_PAUSE  equ 2
ST_DYING  equ 3
ST_LOST   equ 4
ST_WIN    equ 5
ST_DONE   equ 6
ST_OVER   equ 7
ST_EXIT   equ 8

; scan codes
K_ESC     equ 0x01
K_ENTER   equ 0x1c
K_SPACE   equ 0x39
K_SHIFT   equ 0x2a
K_LEFT    equ 0x4b
K_RIGHT   equ 0x4d
K_UP      equ 0x48
K_DOWN    equ 0x50
K_P       equ 0x19
K_T       equ 0x14              ; debug: time = 5
K_C       equ 0x2e              ; debug: coins = 99


; ======================= program modules ========================
%include "CORE.INC"
%include "GRAPHICS.INC"
%include "HERO.INC"
%include "ENEMIES.INC"
%include "SOUND.INC"                 ; bonus: sound effects
%include "HISCORE.INC"               ; bonus: saved high score
%include "POPUP.INC"                 ; bonus: floating score pop-ups
; ======================= variables ==============================
bufseg    dw 0                  ; segment of the frame buffer
oldkb     dd 0                  ; old INT 9 handler (offset, segment)
oldtimer  dd 0                  ; old INT 8 handler
ticks     dw 0                  ; +1 every timer tick (30 per second)
lasttick  dw 0                  ; last tick used by the main loop
tickacc   dw 0                  ; when to call the old timer handler
keys      times 128 db 0        ; key table: 1 = key held down
lastkey   db 0                  ; last key pressed (for menus)
state     dw ST_TITLE
menusel   dw 0                  ; 0 = START GAME, 1 = EXIT
frame     dw 0                  ; frame counter for animations
timer     dw 0                  ; timer of the current state
camx      dw 0                  ; camera x (world x of the left edge)
scorelo   dw 0                  ; 32-bit score: low word
scorehi   dw 0                  ;               high word
coins     dw 0
lives     dw 3
gtime     dw 300                ; level clock in seconds
secticks  dw 0                  ; ticks of the current second
bonus     dw 0                  ; time bonus of the level
prelo     dw 0                  ; score before the bonus: low word
prehi     dw 0                  ;                         high word
hp        dw 1                  ; 1 = Small Mario, 2 = Super Mario
facing    dw 0                  ; 0 = right, 1 = left
invuln    dw 0                  ; blink time after being hurt
chain     dw 0                  ; stomps without touching the ground
jumplock  db 0                  ; 1 = Space must be released first
touchflag db 0                  ; 1 = flag pole touched
oldy      dw 0                  ; Mario's y in the previous frame
flagx     dw 0                  ; x of the flag pole
hidehero  dw 0                  ; 1 = Mario is not drawn
popx      dw 0                  ; coin popping out of a "?" block
popy      dw 0
poptime   dw 0
hero      times ESIZE db 0      ; Mario's record
enemies   times MAXEN*ESIZE db 0  ; Goombas, Koopas, shells, mushrooms
popups    times MAXPOP*PSIZE db 0 ; floating score numbers (bonus)
font      times 1024 db 0       ; copy of the BIOS 8x8 font
map       times MAP_W*MAP_H db 0  ; working copy of the level

; ======================= tables =================================
updtab    dw TitleUpd, PlayUpd, PauseUpd, DyingUpd
          dw LostUpd, WinUpd, EnterUpd, EnterUpd
drawtab   dw TitleDraw, DrawGame, PauseDraw, DrawGame
          dw LostDraw, DrawGame, DoneDraw, OverDraw
chainpts  dw 100, 200, 400, 500, 800, 1000, 2000, 4000, 5000, 8000
flagpts   dw 5000, 5000, 5000, 5000, 2000, 800, 400, 400, 100, 100
tilechars db '.#B?ME[]{}So|^'   ; map letter -> tile code 0..13
tilespr   dw 0, spr_ground, spr_brick, spr_qblock, spr_qblock, spr_empty
          dw spr_pipetop, spr_pipetop, spr_pipe, spr_pipe, spr_stair
          dw spr_coin, spr_pole, spr_top
tilemir   db 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0
enspr     dw 0, spr_goomba, spr_koopa, spr_shell, spr_flat, spr_mush
herospr   dw spr_mstand, spr_mrun, spr_mjump, spr_sstand, spr_srun, spr_sjump

; enemy start table: type, x (all stand on the ground, row 9)
enstart   dw EN_GOOMBA, 192
          dw EN_GOOMBA, 480
          dw EN_GOOMBA, 512
          dw EN_KOOPA, 544
          dw EN_GOOMBA, 688
          dw EN_KOOPA, 736
          dw 0

; clouds and bushes: x, y, sprite (clouds use half the camera speed)
cloud_list dw 40, 28, spr_cloud
          dw 210, 44, spr_cloud
          dw 380, 28, spr_cloud
          dw 520, 48, spr_cloud
          dw 600, 32, spr_cloud
          dw -1
bush_list dw 16, 144, spr_bush
          dw 150, 144, spr_bush
          dw 430, 144, spr_bush
          dw 640, 144, spr_bush
          dw -1

; palette: colour index (a letter), red, green, blue (0 to 63)
paltab    db 'C', 23, 36, 63     ; sky blue
          db 'K', 0, 0, 0        ; black
          db 'W', 63, 63, 63     ; white
          db 'R', 54, 10, 4      ; red
          db 'S', 63, 44, 30     ; skin
          db 'B', 36, 20, 6      ; brown
          db 'b', 18, 8, 2       ; dark brown
          db 'O', 52, 28, 10     ; orange
          db 'Y', 63, 52, 8      ; yellow
          db 'y', 46, 28, 2      ; dark yellow
          db 'G', 10, 44, 10     ; green
          db 'g', 2, 24, 2       ; dark green
          db 'l', 36, 60, 30     ; light green
          db 'U', 10, 18, 54     ; blue
          db 'L', 46, 46, 46     ; light grey
          db 'D', 22, 22, 22     ; dark grey
          db 'N', 1, 1, 9        ; dark blue
          db 'T', 50, 37, 22     ; tan (stairs)
          db 'P', 52, 58, 63     ; pale blue (cloud shade)
          db 0

; ======================= texts and screen layouts ===============
s_title1  db 'S U P E R   M A R I O', 0
s_title2  db 'E N G I N E', 0
s_start   db 'START GAME', 0
s_exit    db 'EXIT', 0
s_team1   db 'SIDRA NOUREEN     25F-3020', 0
s_team2   db 'TUBA FATIMA       25F-3058', 0
s_help    db 'UP/DOWN: MOVE    ENTER: SELECT', 0
s_hud     db 'SCORE   COINS  WORLD  TIME LIVES HEALTH', 0
s_world   db '1-1', 0
s_world1  db 'WORLD 1-1', 0
s_x       db 'x', 0
s_paused  db 'PAUSED', 0
s_phelp   db 'P:RESUME  ESC:TITLE', 0
s_over    db 'GAME OVER', 0
s_final   db 'FINAL SCORE', 0
s_enter   db 'PRESS ENTER', 0
s_done    db 'LEVEL COMPLETE!', 0
s_score   db 'SCORE', 0
s_coins   db 'COINS', 0
s_timel   db 'TIME LEFT', 0
s_bonus   db 'TIME BONUS', 0
s_xfifty  db 'x 50 =', 0
s_plus    db '+', 0
s_cont    db 'Press ENTER to continue', 0
s_left    db 'LIVES LEFT', 0

; each item: x, y, colour, string or variable, digits (0 = string)
title_list dw 76, 26, YELLOW, s_title1, 0
          dw 116, 48, WHITE, s_title2, 0
          dw 56, 118, BLACK, s_team1, 0
          dw 56, 130, BLACK, s_team2, 0
          dw 40, 192, BLACK, s_help, 0
          dw -1
hud_list  dw 8, 0, WHITE, s_hud, 0
          dw 8, 8, WHITE, scorelo, 6
          dw 72, 8, WHITE, s_x, 0
          dw 80, 8, WHITE, coins, 2
          dw 136, 8, WHITE, s_world, 0
          dw 184, 8, WHITE, gtime, 3
          dw 224, 8, WHITE, s_x, 0
          dw 232, 8, WHITE, lives, 2
          dw -1
pause_list dw 136, 86, YELLOW, s_paused, 0
          dw 84, 102, WHITE, s_phelp, 0
          dw -1
lost_list dw 124, 70, WHITE, s_world1, 0
          dw 152, 96, WHITE, s_x, 0
          dw 168, 96, WHITE, lives, 2
          dw 120, 110, YELLOW, s_left, 0
          dw -1
done_list dw 100, 40, YELLOW, s_done, 0
          dw 48, 72, WHITE, s_score, 0
          dw 160, 72, WHITE, prelo, 6
          dw 48, 90, WHITE, s_coins, 0
          dw 160, 90, WHITE, s_x, 0
          dw 176, 90, WHITE, coins, 2
          dw 48, 108, WHITE, s_timel, 0
          dw 160, 108, WHITE, gtime, 3
          dw 192, 108, WHITE, s_xfifty, 0
          dw 48, 126, WHITE, s_bonus, 0
          dw 160, 126, WHITE, s_plus, 0
          dw 48, 144, WHITE, s_final, 0
          dw 160, 144, YELLOW, scorelo, 6
          dw 68, 168, LGREEN, s_cont, 0
          dw -1
over_list dw 124, 76, RED, s_over, 0
          dw 72, 100, WHITE, s_final, 0
          dw 192, 100, WHITE, scorelo, 6
          dw 116, 120, YELLOW, s_enter, 0
          dw -1

; ======================= level map (60 x 12) ====================
; . sky  # ground  B brick  ? coin block  M mushroom block  E empty
; [ ] pipe top  { } pipe body  S stair  o coin  | ^ flag pole
map_orig:
db '............................................................'
db '............................................................'
db '..............................?........................^....'
db '.......................................................|....'
db '............................oo.o.......................|....'
db '.......................................................|....'
db '.....?..BMB?B...............BBBB..........M.?......S...|....'
db '....................oo..[]........................SS...|....'
db '...............[].......{}...........ooo.........SSS...|....'
db '...............{}.......{}....................ooSSSS...S....'
db '####################..###############...####################'
db '####################..###############...####################'

; ======================= sprites ================================
; one letter = one pixel colour (see paltab), '.' = transparent
spr_start:
spr_mstand:
db '.....RRRRR......'
db '....RRRRRRRRR...'
db '....BBBSSKS.....'
db '...BSBSSSKSSS...'
db '...BSBBSSSKSSS..'
db '...BBSSSSKKKK...'
db '.....SSSSSSS....'
db '....RRURRR......'
db '...RRRURRURRR...'
db '..RRRRUUUURRRR..'
db '..SSRUYUUYURSS..'
db '..SSSUUUUUUSSS..'
db '..SSUUUUUUUUSS..'
db '....UUU..UUU....'
db '...BBB....BBB...'
db '..BBBB....BBBB..'
spr_mrun:
db '.....RRRRR......'
db '....RRRRRRRRR...'
db '....BBBSSKS.....'
db '...BSBSSSKSSS...'
db '...BSBBSSSKSSS..'
db '...BBSSSSKKKK...'
db '.....SSSSSSS....'
db '....RRRRUR..S...'
db '..SSRRRRUURSSS..'
db '..SSSRRUUUURSS..'
db '..SS.UUUYUUU....'
db '.....UUUUUUUU...'
db '....UUUUUUUUUU..'
db '...BBUUU..UUBB..'
db '..BBBB.....BBB..'
db '...........BB...'
spr_mjump:
db '.............SSS'
db '......RRRRR..SSS'
db '.....RRRRRRRRRSS'
db '.....BBBSSKS.RRR'
db '....BSBSSSKSSRRR'
db '....BSBBSSSKSSSR'
db '....BBSSSSKKKKR.'
db '......SSSSSSSR..'
db '..RRRRRURRRUR...'
db '.RRRRRRRUUURR..B'
db 'SSRRRRRUYUUYU.BB'
db 'SSS..UUUUUUUUUBB'
db '.S.BUUUUUUUUUUBB'
db '..BBBUUUUUUUUUBB'
db '.BBBUUUUUUU.....'
db '.B..UUUU........'
; Super Mario: 16 x 32 sprites
spr_sstand:
db '.....RRRRRR.....'
db '....RRRRRRRRRR..'
db '....RRRRRRRRRRR.'
db '....BBBSSSKS....'
db '...BSSBSSSKSSS..'
db '...BSSBBSSSKSSS.'
db '...BBSSSSSKKKKK.'
db '...BBSSSSSSKKKK.'
db '.....SSSSSSSSS..'
db '......SSSSSS....'
db '....RRRURRRR....'
db '..RRRRRURRRURR..'
db '.RRRRRRUUUURRRR.'
db 'RRRRRRRUYUYURRRR'
db 'RRRRRRUUUUUUURRR'
db 'SSRRRUUUUUUUURSS'
db 'SSSRUUUUUUUUURSS'
db 'SSSSUUUUUUUUUSSS'
db 'SSS.UUUUUUUUU.SS'
db '...UUUUUUUUUUU..'
db '..UUUUUUUUUUUUU.'
db '..UUUUUU.UUUUUU.'
db '..UUUUU...UUUUU.'
db '..UUUUU...UUUUU.'
db '..UUUU.....UUUU.'
db '..UUUU.....UUUU.'
db '..UUUU.....UUUU.'
db '...UUU.....UUU..'
db '..BBBB.....BBBB.'
db '.BBBBB.....BBBBB'
db 'BBBBBB.....BBBBB'
db 'BBBBB.......BBBB'
spr_srun:
db '.....RRRRRR.....'
db '....RRRRRRRRRR..'
db '....RRRRRRRRRRR.'
db '....BBBSSSKS....'
db '...BSSBSSSKSSS..'
db '...BSSBBSSSKSSS.'
db '...BBSSSSSKKKKK.'
db '...BBSSSSSSKKKK.'
db '.....SSSSSSSSS..'
db '......SSSSSS....'
db '....RRRRURRR....'
db '...RRRRRURRRR...'
db '..RRRRRRUURRRR..'
db '..RRRRRUYUURRRSS'
db '..RRRRUUUUUURSSS'
db '...RRRUUUUUUUSSS'
db '...SSSUUUUUUUSS.'
db '..SSSSUUUUUUUU..'
db '..SSS.UUUUUUUU..'
db '.....UUUUUUUUUU.'
db '....UUUUUUUUUUUU'
db '...UUUUUU..UUUUU'
db '..UUUUUU....UUUU'
db '.UUUUUU......UUU'
db '.UUUUU.......UUU'
db 'UUUUU........UUU'
db 'UUUU.........BBB'
db 'BBB..........BBB'
db 'BBBB.........BBB'
db 'BBBBB.........BB'
db '.BBBB...........'
db '..BB............'
spr_sjump:
db '..............SS'
db '.....RRRRRR..SSS'
db '....RRRRRRRRRSSS'
db '....RRRRRRRRRRSS'
db '....BBBSSSKS.RRR'
db '...BSSBSSSKSSRRR'
db '...BSSBBSSSKSSRR'
db '...BBSSSSSKKKKR.'
db '...BBSSSSSSKKKR.'
db '.....SSSSSSSSR..'
db '..RRRRRSSSSRR...'
db '.RRRRRRURRRUR...'
db 'RRRRRRRUUUURR...'
db 'RRRRRRUYUUYU....'
db 'SSRRRUUUUUUU....'
db 'SSSRUUUUUUUUU...'
db 'SSS.UUUUUUUUUU..'
db '...UUUUUUUUUUUU.'
db '..UUUUUUUUUUUUUB'
db '..UUUUUU..UUUUBB'
db '.UUUUUU....UUUBB'
db '.UUUUU.....UUBBB'
db 'BUUUU.......BBBB'
db 'BBUU........BBB.'
db 'BBB.............'
db 'BBBB............'
db '.BBB............'
times 5*16 db '.'
spr_goomba:
db '......BBBB......'
db '.....BBBBBB.....'
db '....BBBBBBBB....'
db '...BBBBBBBBBB...'
db '..BKKBBBBBBKKB..'
db '.BBBWKKBBKKWBBB.'
db '.BBBWKWBBWKWBBB.'
db 'BBBBWWWBBWWWBBBB'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBBBBBBBBBBBBB'
db '.BBBBSSSSSSBBBB.'
db '.....SSSSSS.....'
db '....SSSSSSSSKK..'
db '..KKKSSSSSSKKKK.'
db '.KKKKKSSSSKKKKK.'
db '..KKKKK...KKKK..'
spr_flat:
times 10*16 db '.'
db '....BBBBBBBB....'
db '..BBKKBBBBKKBB..'
db '.BBBWWBBBBWWBBB.'
db 'BBBBBBBBBBBBBBBB'
db '..SSSSSSSSSSSS..'
db '.KKKKK....KKKKK.'
spr_koopa:
db '.YYY............'
db 'YYWKY...........'
db 'YYKKY...........'
db 'YYYYY...........'
db '.YYYY....GGGG...'
db '..YYY...GGWGGG..'
db '...YY..GGWGGWGG.'
db '...YY.GWGGGGGWG.'
db '...YYGWWGGGGWWG.'
db '....YGWGGWWGGWG.'
db '....YWWWWWWWWWW.'
db '...WYYWWWWWWWW..'
db '..YYYYYW..YYYY..'
db '..YYYY.....YYYY.'
db '.WWWW.....WWWW..'
db '.WWWW....WWWWW..'
spr_shell:
times 5*16 db '.'
db '.....GGGGGG.....'
db '...GGWGGGGWGG...'
db '..GWGGWWWWGGWG..'
db '.GWGGWGGGGWGGWG.'
db '.GWGWGGGGGGWGWG.'
db '.GWWWWWWWWWWWWG.'
db 'WWWWWWWWWWWWWWWW'
db '.YYYYYYYYYYYYYY.'
db '..YYYYYYYYYYYY..'
db '...WWWWWWWWWW...'
db '................'
spr_mush:
db '.....RRRRRR.....'
db '...RRWWWRRRRR...'
db '..RWWWWWRRRWWR..'
db '.RRWWWWWRRRWWWR.'
db '.RRRWWWRRRRRWWR.'
db 'RRRRRRRRRRRRRRRR'
db 'RRWWWRRRRRRWWWRR'
db 'RWWWWWRRRRWWWWWR'
db 'RWWWWWRRRRWWWWWR'
db '.RWWWRRRRRRWWWR.'
db '..KSSSSSSSSSSK..'
db '...SSSKSSKSSS...'
db '...SSSKSSKSSS...'
db '...SSSSSSSSSS...'
db '....SSSSSSSS....'
db '.....SSSSSS.....'
spr_coin:
db '................'
db '......YYYY......'
db '.....YYYYYY.....'
db '....YYWWYYYy....'
times 8 db '....YWYYYYYy....'
db '....YYYYYYyy....'
db '.....YyyyyY.....'
db '......YYYY......'
db '................'
spr_ground:
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGGGGGG'
db 'gggggggggggggggg'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBOBBBBBBBBBBB'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBBBBBBBBBOBBB'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBBBBBBBBBBBBB'
db 'BBOBBBBBBOBBBBBB'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBBBBBBBBBBBOB'
db 'BBBBBBBBBBBBBBBB'
db 'BBBBBBBBBBBBBBBB'
spr_brick:
db 'bbbbbbbbbbbbbbbb'
db 'OOOOOOObOOOOOOOb'
db 'OOOOOOObOOOOOOOb'
db 'OOOOOOObOOOOOOOb'
db 'bbbbbbbbbbbbbbbb'
db 'OOObOOOOOOObOOOO'
db 'OOObOOOOOOObOOOO'
db 'OOObOOOOOOObOOOO'
db 'bbbbbbbbbbbbbbbb'
db 'OOOOOOObOOOOOOOb'
db 'OOOOOOObOOOOOOOb'
db 'OOOOOOObOOOOOOOb'
db 'bbbbbbbbbbbbbbbb'
db 'OOObOOOOOOObOOOO'
db 'OOObOOOOOOObOOOO'
db 'OOObOOOOOOObOOOO'
spr_qblock:
db 'bbbbbbbbbbbbbbbb'
db 'bYYYYYYYYYYYYYYb'
db 'bYbYYYYYYYYYYbYb'
db 'bYYYYbbbbbYYYYYb'
db 'bYYYbbYYYbbYYYYb'
db 'bYYYbbYYYbbYYYYb'
db 'bYYYYYYYYbbYYYYb'
db 'bYYYYYYYbbYYYYYb'
db 'bYYYYYYbbYYYYYYb'
db 'bYYYYYYbbYYYYYYb'
db 'bYYYYYYYYYYYYYYb'
db 'bYYYYYYbbYYYYYYb'
db 'bYYYYYYbbYYYYYYb'
db 'bYbYYYYYYYYYYbYb'
db 'bYYYYYYYYYYYYYYb'
db 'bbbbbbbbbbbbbbbb'
spr_empty:
db 'bbbbbbbbbbbbbbbb'
db 'bBBBBBBBBBBBBBBb'
db 'bBbBBBBBBBBBBbBb'
times 10 db 'bBBBBBBBBBBBBBBb'
db 'bBbBBBBBBBBBBbBb'
db 'bBBBBBBBBBBBBBBb'
db 'bbbbbbbbbbbbbbbb'
spr_stair:
db 'bbbbbbbbbbbbbbbb'
times 14 db 'bTTTTTTTTTTTTTTb'
db 'bbbbbbbbbbbbbbbb'
spr_pipetop:
db 'KKKKKKKKKKKKKKKK'
times 14 db 'KgllGGGGGGGGGGGG'
db 'KKKKKKKKKKKKKKKK'
spr_pipe:
times 16 db 'CCKgllGGGGGGGGGG'
spr_pole:
times 16 db '.......LL.......'
spr_top:
db '......gggg......'
db '.....gGGGGg.....'
db '.....gGGGGg.....'
db '......gggg......'
db 'WWWWWWWLL.......'
db '.WWWWWWLL.......'
db '..WWGWWLL.......'
db '...WGGWLL.......'
db '....WWWLL.......'
db '.....WWLL.......'
db '......WLL.......'
times 5 db '.......LL.......'
spr_cloud:
db '................'
db '................'
db '................'
db '................'
db '................'
db '................'
db '............W...'
db '.........WWWWWWW'
db '........WWWWWWWW'
db '........WWWWWWWW'
db '........WWWWWWWW'
db '.......WWWWWWWWW'
db '........WWWWWWWW'
db '........PPPPPPPP'
db '........PPPPPPPP'
db '................'
db '................'
db '......W.........'
db '...WWWWWWW......'
db '..WWWWWWWWW.....'
db '.WWWWWWWWWWW....'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'WWWWWWWWWWWWWWWW'
db 'P.PPPPPPPPPPPPPP'
db 'P..PPPPPPP..PPPP'
db '................'
db '................'
db '................'
db '................'
db '................'
db 'W...............'
db 'WWWW............'
db 'WWWWW...........'
db 'WWWWWW..........'
db 'WWWWWW..W.......'
db 'WWWWWWWWWWW.....'
db 'WWWWWWWWWWWW....'
db 'WWWWWWWWWWWW....'
db 'WWWWWWWWWWWWW...'
db 'PPPPPPPPPPPP....'
db 'PPPPPPPPPPPP....'
db '................'
spr_bush:
db '................'
db '................'
db '...............g'
db '...............g'
db '.........g....gG'
db '......gggGggg.gG'
db '.....gGGGGGGGgGG'
db '....gGllGGGGGGGG'
db '....gGGGGGGGGGGG'
db '....gGGGGGGGGGGG'
db '...gGGGGGGGGGGGG'
db '....gGGGGGGGGGGG'
db '....gGGGGGGGGGGg'
db '....gGGGGGGGGGg.'
db '.....gGGGGGGGg..'
db '......ggggggg...'
db '..ggggggg.......'
db 'ggGGGGGGGgg.....'
db 'GGGGGGGGGGGg....'
db 'GllGGGGGGGGg...g'
db 'GGGGGGGGGGGGg.gG'
db 'GGGGGGGGGGGGGgGG'
db 'GGGGGGGGGGGGGGGl'
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGGGGGG'
db 'GGGGGGGGGGGggGGG'
db 'ggGGGGGGGgg..gGG'
db '..gggGggg.....gG'
db '.....g.........g'
db '................'
db '................'
db '..g.............'
db 'ggGggg..........'
db 'GGGGGGg.........'
db 'GGGGGGGg........'
db 'lGGGGGGGgg......'
db 'GGGGGGGGGGggg...'
db 'GGGGGGGGGGGGGg..'
db 'GGGGGGGllGGGGg..'
db 'GGGGGGGGGGGGGg..'
db 'GGGGGGGGGGGGGGg.'
db 'GGGGGGGGGGGGGg..'
db 'GGGGGGGGGGGGGg..'
db 'GGGGGGGGGGGGGg..'
db 'ggggggggggggg...'
spr_end:

