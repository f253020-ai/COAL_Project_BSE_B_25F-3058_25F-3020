; ================================================================
;  MODULE 2 - GRAPHICS
;  Written by: Member 2 - Tuba Fatima (25F-3058)
;  Manual modules: 2, 3 (drawing), 4, 5, 6 (drawing), 13 (HUD)
;  Contains: frame buffer, sprites, tiles, text, numbers, HUD, clouds and bushes
; ================================================================

; ======================= drawing ================================
; DrawGame - draws the level, enemies, Mario and the HUD
; in: none   out: frame buffer   changes: none
DrawGame:
    push SKY
    call ClearBuffer
    push cloud_list                     ; far clouds move at half speed
    push 1
    call DrawDecor
    push bush_list                      ; bushes move with the ground
    push 0
    call DrawDecor
    call DrawMap
    call DrawEntities
    call DrawHero
    call DrawPopups                     ; bonus: floating score numbers
    call DrawHUD
    push 0
    push 192
    push 320
    push 8
    push BLACK
    call FillRect                       ; bottom 8 rows stay black
    ret

; DrawMap - draws the 20 (+1) visible tile columns
; in: camx   out: frame buffer   changes: none
DrawMap:
    pusha
    mov ax, [camx]
    mov si, ax
    shr si, 4                           ; first column = camx / 16
    add si, map+MAP_W                   ; address of that column in row 1
    and ax, 15
    neg ax
    mov dx, ax                          ; its screen x = -(camx mod 16)
    mov cx, 21
.column_loop:
    mov di, si
    mov bx, 1                           ; rows 1 to 11 (row 0 is the HUD)
.row_loop:
    mov al, [di]
    xor ah, ah
    push dx
    push bx
    push ax
    call DrawTile
    add di, MAP_W                       ; same column, next row
    inc bx
    cmp bx, MAP_H
    jb .row_loop
    add dx, 16
    inc si
    loop .column_loop
    popa
    ret

; DrawTile - draws one map tile
; in: screen x, row, tile code (stack)   out: frame buffer
; changes: none
DrawTile:
    push bp
    mov bp, sp
    pusha
    mov bx, [bp+4]                      ; tile code
    or bx, bx
    jz .tile_end                        ; sky: nothing to draw
    mov di, [bp+6]
    shl di, 4                           ; y = row * 16
    mov dx, [bp+8]                      ; screen x
    cmp bx, T_COIN
    jae .slow_draw                      ; coin and pole have transparent pixels
    cmp byte [tilemir+bx], 0
    jne .slow_draw                      ; mirrored tile
    cmp dx, 320-16
    ja .slow_draw                       ; not fully on the screen
    push es                             ; fast way: copy rows with block moves
    mov es, [bufseg]
    mov ax, di
    shl di, 8
    shl ax, 6
    add di, ax
    add di, dx                          ; di = y * 320 + x
    shl bx, 1
    mov si, [tilespr+bx]
    mov dx, 16
.row_copy:
    mov cx, 8
    rep movsw                           ; one row = 16 pixels = 8 words
    add di, 320-16                      ; start of the next row
    dec dx
    jnz .row_copy
    pop es
    jmp .tile_end
.slow_draw:
    push dx                             ; slow way: DrawSprite with clipping
    push di
    mov al, [tilemir+bx]
    xor ah, ah
    shl bx, 1
    push word [tilespr+bx]
    push ax
    call DrawSprite
.tile_end:
    popa
    pop bp
    ret 6

; DrawEntities - enemies, shells, mushrooms and the popping coin
; in: enemies, camx   out: frame buffer   changes: none
DrawEntities:
    pusha
    mov si, enemies
    mov cx, MAXEN
.entity_loop:
    mov bl, [si+E_TYPE]
    or bl, bl
    jz .next_entity
    test bl, 0x80
    jnz .next_entity                    ; waiting enemies are off the screen
    mov ax, [si+E_X]
    sub ax, [camx]                      ; screen x = world x - camera x
    cmp ax, -16
    jle .next_entity
    cmp ax, 320
    jge .next_entity
    mov dx, 0                           ; sprites look left; mirror if moving right
    cmp word [si+E_VX], 0
    jle .set_mirror
    mov dx, 1
.set_mirror:
    cmp bl, EN_GOOMBA
    jne .pick_sprite
    mov dx, [frame]                     ; Goomba walks: mirror every 8 frames
    shr dx, 3
    and dx, 1
.pick_sprite:
    xor bh, bh
    shl bx, 1
    push ax
    push word [si+E_Y]
    push word [enspr+bx]
    push dx
    call DrawSprite
.next_entity:
    add si, ESIZE
    loop .entity_loop
    cmp word [poptime], 0
    je .entities_done
    mov ax, [popx]
    sub ax, [camx]
    push ax
    push word [popy]
    push spr_coin
    push 0
    call DrawSprite
.entities_done:
    popa
    ret

; DrawHero - Mario with the pose for his movement (blinks if hurt)
; in: hero, hp, facing   out: frame buffer   changes: none
DrawHero:
    pusha
    cmp word [hidehero], 0
    jne .hero_done
    cmp word [invuln], 0
    je .pick_pose
    test word [frame], 2
    jnz .hero_done                      ; blinking: skip some frames
.pick_pose:
    mov si, 0                           ; pose: 0 stand, 1 run, 2 jump
    cmp byte [hero+E_GND], 0
    jne .on_ground
    mov si, 2
    jmp .pose_ready
.on_ground:
    cmp word [hero+E_VX], 0
    je .pose_ready
    test word [frame], 4
    jz .pose_ready                      ; running: change the frame every 4
    mov si, 1
.pose_ready:
    shl si, 1
    mov ax, [facing]                    ; bit 0: mirror when facing left
    cmp word [hp], 2
    jne .hero_position
    or ax, 2                            ; bit 1: Super Mario is 16 x 32
    add si, 6
.hero_position:
    mov bx, [hero+E_X]
    sub bx, [camx]
    push bx
    push word [hero+E_Y]
    push word [herospr+si]
    push ax
    call DrawSprite
.hero_done:
    popa
    ret

; DrawHUD - score, coins, world, time, lives and health hearts
; in: none   out: frame buffer   changes: none
DrawHUD:
    push ax
    push 0
    push 0
    push 320
    push 16
    push BLACK
    call FillRect
    push hud_list
    call DrawList
    push 272                            ; heart 1 (character 3 of the font)
    push 8
    push RED
    push 3
    call DrawChar
    mov ax, GREY                        ; heart 2 is filled for Super Mario
    cmp word [hp], 2
    jne .second_heart
    mov ax, RED
.second_heart:
    push 280
    push 8
    push ax
    push 3
    call DrawChar
    pop ax
    ret

; ======================= graphics routines ======================
; ClearBuffer - fills the whole frame buffer with one colour
; in: colour (stack)   out: frame buffer   changes: none
ClearBuffer:
    push bp
    mov bp, sp
    pusha
    push es
    mov es, [bufseg]
    xor di, di
    mov al, [bp+4]
    mov ah, al                          ; two pixels in one word
    mov cx, 32000
    rep stosw                           ; 64000 bytes in one block fill
    pop es
    popa
    pop bp
    ret 2

; CopyBuffer - copies the frame buffer to video memory (0xA000)
; in: none   out: screen   changes: none
CopyBuffer:
    pusha
    push ds
    push es
    mov ax, 0xa000
    mov es, ax
    mov ds, [bufseg]                    ; ds:si = buffer, es:di = screen
    xor si, si
    xor di, di
    mov cx, 32000
    rep movsw                           ; one block move of 64000 bytes
    pop es
    pop ds
    popa
    ret

; PutPixel - one pixel into the frame buffer (offset = y*320 + x)
; in: x, y, colour (stack)   out: frame buffer   changes: none
PutPixel:
    push bp
    mov bp, sp
    pusha
    push es
    mov es, [bufseg]
    mov di, [bp+6]                      ; y
    mov ax, di
    shl di, 8                           ; y * 256
    shl ax, 6                           ; y * 64
    add di, ax                          ; y * 320
    add di, [bp+8]                      ; + x
    mov al, [bp+4]
    mov [es:di], al
    pop es
    popa
    pop bp
    ret 6

; FillRect - filled rectangle, one block fill per row
; in: x, y, w, h, colour (stack)   out: frame buffer   changes: none
FillRect:
    push bp
    mov bp, sp
    pusha
    push es
    mov es, [bufseg]
    mov di, [bp+10]                     ; y
    mov ax, di
    shl di, 8
    shl ax, 6
    add di, ax
    add di, [bp+12]                     ; di = y * 320 + x
    mov al, [bp+4]                      ; colour
    mov dx, [bp+6]                      ; rows
.fill_row:
    push di
    mov cx, [bp+8]                      ; width
    rep stosb
    pop di
    add di, 320
    dec dx
    jnz .fill_row
    pop es
    popa
    pop bp
    ret 10

; DrawBox - black box with a yellow border
; in: x, y, w, h (stack)   out: frame buffer   changes: none
DrawBox:
    push bp
    mov bp, sp
    push ax
    push word [bp+10]
    push word [bp+8]
    push word [bp+6]
    push word [bp+4]
    push YELLOW
    call FillRect                       ; outer rectangle = border
    mov ax, [bp+10]
    add ax, 3
    push ax
    mov ax, [bp+8]
    add ax, 3
    push ax
    mov ax, [bp+6]
    sub ax, 6
    push ax
    mov ax, [bp+4]
    sub ax, 6
    push ax
    push BLACK
    call FillRect                       ; inner rectangle
    pop ax
    pop bp
    ret 8

; DrawSprite - 16 pixel wide sprite: transparency, mirroring, clipping
; in: x, y, address, flags (stack)  flags: bit 0 = mirror,
;     bit 1 = tall sprite (16 x 32)   changes: none
DrawSprite:
    push bp
    mov bp, sp
    pusha
    push es
    mov es, [bufseg]
    mov si, [bp+6]                      ; sprite pixels
    mov bx, 1                           ; bx = +1: draw left to right
    test byte [bp+4], 1
    jz .set_rows
    mov bx, -1                          ; mirrored: right to left
.set_rows:
    mov cx, 16
    test byte [bp+4], 2
    jz .row_loop
    mov cx, 32                          ; tall sprite: 32 rows
.row_loop:
    push cx
    mov di, [bp+8]                      ; y of this row
    cmp di, 200
    jae .skip_row                       ; above or below the screen: skip row
    mov ax, di
    shl di, 8
    shl ax, 6
    add di, ax                          ; di = y * 320
    mov dx, [bp+10]                     ; dx = x of the pixel
    cmp bx, 1
    je .pixel_start
    add dx, 15                          ; mirrored: start at the right side
.pixel_start:
    add di, dx                          ; di = address of the pixel
    mov cx, 16
.pixel_loop:
    lodsb                               ; colour of the next pixel
    or al, al
    jz .next_pixel                      ; colour 0 is transparent
    cmp dx, 320
    jae .next_pixel                     ; off the left/right edge
    mov [es:di], al                     ; (a negative x is a big unsigned number)
.next_pixel:
    add dx, bx
    add di, bx
    loop .pixel_loop
    jmp .row_done
.skip_row:
    add si, 16                          ; skip the pixels of this row
.row_done:
    pop cx
    inc word [bp+8]                     ; next screen row
    loop .row_loop
    pop es
    popa
    pop bp
    ret 8

; DrawChar - one 8 x 8 character from the font, bit by bit
; in: x, y, colour, character (stack)   out: frame buffer
; changes: none
DrawChar:
    push bp
    mov bp, sp
    pusha
    push es
    mov es, [bufseg]
    mov si, [bp+4]                      ; character code
    shl si, 3                           ; 8 bytes per character
    add si, font
    mov di, [bp+8]                      ; y
    mov ax, di
    shl di, 8
    shl ax, 6
    add di, ax
    add di, [bp+10]                     ; di = y * 320 + x
    mov al, [bp+6]                      ; colour
    mov dx, 8
.char_row:
    mov ah, [si]                        ; 8 pixels of this row as bits
    inc si
    mov cx, 8
.char_pixel:
    shl ah, 1                           ; next bit goes into the carry flag
    jnc .next_pixel
    mov [es:di], al
.next_pixel:
    inc di
    loop .char_pixel
    add di, 320-8
    dec dx
    jnz .char_row
    pop es
    popa
    pop bp
    ret 8

; DrawString - text that ends with 0
; in: x, y, colour, string address (stack)   out: frame buffer
; changes: none
DrawString:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+4]
    mov bx, [bp+10]                     ; x of the next character
.next_char:
    lodsb
    or al, al
    jz .string_done
    xor ah, ah
    push bx
    push word [bp+8]
    push word [bp+6]
    push ax
    call DrawChar
    add bx, 8
    jmp .next_char
.string_done:
    popa
    pop bp
    ret 8

; DrawNumber - 32-bit number as decimal digits with leading zeros
; in: x, y, colour, high word, low word, digits (stack)
; out: frame buffer   changes: none
DrawNumber:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+8]                      ; high word
    mov di, [bp+6]                      ; low word
    mov cx, [bp+4]                      ; number of digits
    mov bx, 10
.divide_loop:
    mov ax, si
    xor dx, dx
    div bx                              ; divide the high word by 10
    mov si, ax
    mov ax, di
    div bx                              ; then the low word (with the remainder)
    mov di, ax
    push dx                             ; remainder = next digit from the right
    loop .divide_loop
    mov cx, [bp+4]
    mov bx, [bp+14]                     ; x
.print_loop:
    pop ax                              ; digits come back left to right
    add ax, '0'
    push bx
    push word [bp+12]
    push word [bp+10]
    push ax
    call DrawChar
    add bx, 8
    loop .print_loop
    popa
    pop bp
    ret 12

; DrawList - draws a table of texts and numbers
; in: list address (stack). Item: x, y, colour, address, digits.
;     digits 0 = string, 6 = 32-bit score, else a 16-bit variable.
; out: frame buffer   changes: none
DrawList:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+4]
.next_item:
    mov ax, [si]
    cmp ax, -1
    je .list_done                       ; end of the list
    push ax
    push word [si+2]
    push word [si+4]
    mov bx, [si+6]
    mov cx, [si+8]
    or cx, cx
    jnz .number_item
    push bx
    call DrawString
    jmp .item_done
.number_item:
    xor dx, dx                          ; high word = 0 for 16-bit numbers
    cmp cx, 6
    jne .score_high
    mov dx, [bx+2]                      ; the score: high word follows
.score_high:
    push dx
    push word [bx]
    push cx
    call DrawNumber
.item_done:
    add si, 10
    jmp .next_item
.list_done:
    popa
    pop bp
    ret 2

; SetPalette - writes our colours into the VGA colour registers
; in: paltab   out: VGA palette   changes: none
SetPalette:
    pusha
    mov si, paltab
.palette_loop:
    lodsb                               ; colour index (0 = end of table)
    or al, al
    jz .palette_done
    mov dx, 0x3c8
    out dx, al                          ; select the colour register
    inc dx                              ; 0x3c9 = colour data port
    lodsb
    out dx, al                          ; red   (0 to 63)
    lodsb
    out dx, al                          ; green
    lodsb
    out dx, al                          ; blue
    jmp .palette_loop
.palette_done:
    popa
    ret


; DrawDecor - draws clouds or bushes (each is 3 sprite pieces, 48 wide)
; in: list address, scroll shift (stack)   out: frame buffer
; changes: none. Item = x, y, sprite. Shift 1 = half speed, 0 = full.
DrawDecor:
    push bp
    mov bp, sp
    pusha
    mov si, [bp+6]                      ; list address
    mov cx, [bp+4]                      ; scroll shift
.next_item:
    mov ax, [si]
    cmp ax, -1
    je .decor_done                      ; end of the list
    mov bx, [camx]
    shr bx, cl                          ; camera / 2 for far objects
    sub ax, bx                          ; ax = screen x
    cmp ax, -48
    jle .skip_item                      ; fully left of the screen
    cmp ax, 320
    jge .skip_item                      ; fully right of the screen
    mov dx, [si+4]                      ; first piece of the picture
    mov di, 3
.piece_loop:
    push ax
    push word [si+2]
    push dx
    push 0
    call DrawSprite
    add ax, 16                          ; next piece, 16 pixels to the right
    add dx, 256                         ; next 16 x 16 piece in memory
    dec di
    jnz .piece_loop
.skip_item:
    add si, 6
    jmp .next_item
.decor_done:
    popa
    pop bp
    ret 4

; CountDigits - how many decimal digits a number needs (1 to 5)
; in: number (stack)   out: ax = digits   changes: ax
CountDigits:
    push bp
    mov bp, sp
    push bx
    mov bx, [bp+4]
    mov ax, 5
    cmp bx, 10000
    jae .digits_done
    dec ax
    cmp bx, 1000
    jae .digits_done
    dec ax
    cmp bx, 100
    jae .digits_done
    dec ax
    cmp bx, 10
    jae .digits_done
    dec ax
.digits_done:
    pop bx
    pop bp
    ret 2

