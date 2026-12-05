# COAL_Project_BSE_B_25F-3058_25F-3020
Super Mario Engine: a 16-bit side-scrolling platform game written in x86 Assembly (NASM) for DOSBox. COAL Semester Project, FAST-NUCES Chiniot-Faisalabad.
<div align="center">

# 🍄 SUPER MARIO ENGINE

### A 16-bit platform game written in x86 Assembly (NASM + DOSBox)

![Assembly](https://img.shields.io/badge/Language-x86%20Assembly-blue)
![Assembler](https://img.shields.io/badge/Assembler-NASM-green)
![Platform](https://img.shields.io/badge/Platform-DOSBox-orange)
![Graphics](https://img.shields.io/badge/Graphics-VGA%20Mode%2013h-red)

![Title Screen](screenshots/01_title_screen.png)

</div>

---

## 📖 Project Description

Super Mario Engine is a single-player side-scrolling platform game written
entirely in x86 Assembly language. It runs in Real Mode on a 16-bit processor,
is assembled with NASM and is played in DOSBox. No game engine, graphics library
or high-level language code is used. Everything the player sees and touches is
built by our team, instruction by instruction.

The player controls a plumber-style hero who runs, jumps and stomps across a
scrolling level. Mario collects coins and mushrooms, stomps or avoids enemies,
breaks bricks and hits question blocks. He wins by touching the flag pole at the
end of the level. He starts with 3 lives and loses them by touching enemies,
falling into pits or running out of time.

**Course:** EL2003 Computer Organization and Assembly Language
**University:** National University of Computer & Emerging Sciences, Chiniot-Faisalabad Campus

---

## 👥 Team

| Name | Roll Number | Modules Built |
|------|-------------|---------------|
| Tuba Fatima | 25F-3058 | Modules 2, 4, 5, 11 and parts of 3, 6, 10, 13, 15 |
| Sidra Noureen | 25F-3020 | Modules 1, 7, 8, 9, 12, 14 and parts of 3, 6, 10, 13, 15 |

**Section:** BSE-B
**Instructor:** Muhammad Talha Dar

---

## 🎮 Gameplay Screenshots

| Gameplay with HUD | Scrolling Camera |
|:---:|:---:|
| ![Gameplay](screenshots/02_gameplay_hud.png) | ![Scrolling](screenshots/03_scrolling.png) |

| Super Mario | Enemies and Shell |
|:---:|:---:|
| ![Super Mario](screenshots/04_super_mario.png) | ![Enemies](screenshots/05_enemies_shell.png) |

| Flag Pole | Level Complete |
|:---:|:---:|
| ![Flag Pole](screenshots/06_flag_pole.png) | ![Level Complete](screenshots/07_level_complete.png) |

---

## ✨ Features

- Small Mario and Super Mario with a health system (HP 1 and HP 2)
- Two enemy types: Goomba and Koopa Troopa, with kickable and sliding shells
- Stomp chain scoring, with a 1-UP on the 11th stomp
- Coins, question blocks, bricks and a mushroom power-up
- Flag pole scoring by height, and a time bonus on the Level Complete screen
- Scoring, lives, countdown clock and HUD with hearts
- Scrolling camera that never scrolls back, with clouds and bushes moving at half speed
- Title, Playing, Paused, Dying, Life Lost, Level Complete and Game Over screens
- Restart without relaunching, and a clean exit back to DOS

---

## 🧠 Assembly Concepts Used

| Concept | Where it is used |
|---------|------------------|
| VGA Mode 13h | Drawing pixels, tiles and sprites in segment 0A000h |
| Frame buffer | Off-screen drawing for a flicker-free display |
| Keyboard interrupt (INT 09h) | Own handler, several keys can be held together |
| Timer interrupt (INT 08h) | Game speed (30 ticks per second) and the one-second clock |
| 8.8 fixed-point maths | Mario's position, speed and physics |
| 32-bit arithmetic (ADD/ADC) | Score up to 999,999 |
| String instructions (REP STOSW / MOVSW / MOVSB) | Clearing and copying the frame buffer, restoring the map |
| Stack parameters | Procedures receive their inputs through the stack |
| State machine and jump table | Title, playing, paused, dying, life lost, win, game over |

---

## 📁 Project Files

| File | Purpose |
|------|---------|
| `mario.asm` | Main program: constants, data tables, sprites and the level map |
| `CORE.inc` | Start-up, main loop, keyboard and timer interrupts, game states and screens |
| `GRAPHICS.inc` | Frame buffer, sprites, tiles, text, numbers, HUD, clouds and bushes |
| `HERO.inc` | Mario movement, collision, camera and score |
| `ENEMIES.inc` | Enemies, shells, game rules, death and win sequences |
| `MARIO.COM` | The assembled game, ready to run |
| `screenshots/` | Images used in this README |

---

## 🔧 Tools Used

- NASM (assembler)
- DOSBox v0.74-3 or later

---

## 🏗️ How to Build

1. Install NASM.
2. Open a command prompt in the project folder.
3. Run:

```
nasm -f bin mario.asm -o MARIO.COM
```

All `.inc` files must be in the same folder as `mario.asm`.

---

## ▶️ How to Run

1. Open DOSBox.
2. Mount the project folder:
   ```
   mount c C:\path\to\project
   ```
3. Type `c:` and press Enter.
4. Type `MARIO.COM` and press Enter.

---

## ⌨️ Controls

| Key | Action |
|-----|--------|
| ← Left Arrow | Move left |
| → Right Arrow | Move right |
| Left Shift | Run |
| Space | Jump (hold for a higher jump) |
| ↑ / ↓ Arrow | Move menu highlight |
| Enter | Select in menus, continue on end screens |
| P | Pause / resume |
| Esc | Back to title / exit from title |

---

## 💾 Memory Choices

- **Frame buffer:** The game is a .COM program, so its own 64 KB segment is full. The off-screen frame buffer (64,000 bytes) lives in the next free 64 KB segment, directly after our program segment (program segment + 1000h paragraphs). Everything in a frame is drawn there first, then copied to video memory (segment 0A000h) with one REP MOVSW.
- **Level map:** We keep two copies of the 60 x 12 level. `map_orig` is never changed. `map` is the working copy that changes when blocks are hit or coins are taken. Restarting copies the original back over the working copy with one REP MOVSB.

---

## 🔄 Game States

The game is driven by one state variable and a jump table.

- **TITLE:** Shown at program start and after Game Over or Level Complete. Up/Down moves the highlight. Enter on START begins the game. Enter on EXIT, or Esc, leaves to DOS.
- **PLAYING:** The game is running. P pauses it, Esc returns to the title, Mario dying moves to DYING, and touching the flag pole moves to WIN SEQUENCE.
- **PAUSED:** Everything is frozen and "PAUSED" is shown over the picture. P resumes, Esc returns to the title.
- **DYING:** The death animation plays. When it ends, the game goes to LIFE LOST if lives are left, or to GAME OVER if not.
- **LIFE LOST:** Shows the lives left for about 2 seconds, then the level is reset and the game returns to PLAYING.
- **WIN SEQUENCE:** Mario slides down the pole and walks to the castle, then the game goes to LEVEL COMPLETE.
- **LEVEL COMPLETE:** Shows score, coins and time bonus (time left x 50). Enter returns to the title.
- **GAME OVER:** Shows the final score. Enter returns to the title.
- **EXIT:** Restores the keyboard and timer vectors, returns to text mode and exits to DOS.

---

## 🐞 Debug Keys

These work during gameplay and are for testing only.

| Key | Effect |
|-----|--------|
| T | Sets the time left to 5 seconds |
| C | Sets the coins to 99 |

---

## ⭐ Bonus Features

- Clouds and bushes scroll at half the camera speed for a depth effect.

---

## 📝 Deviations from the Manual

None. The rules and the physics constants follow the project manual and its Appendix A.5.

---

## ⚠️ Known Limitations

- The game has only one level.
- There are no sound effects.
- The high score is not saved when the game exits.

---

<div align="center">

Made by **Tuba Fatima (25F-3058)** and **Sidra Noureen (25F-3020)**
Instructor: Muhammad Talha Dar | BSE-B | Fall 2026

</div>
