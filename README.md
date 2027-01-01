# Street Hoops 3D

![C++](https://img.shields.io/badge/C%2B%2B-11%2B-00599C?logo=cplusplus&logoColor=white)
![OpenGL](https://img.shields.io/badge/OpenGL-GLUT%20%2F%20freeglut-5586A4?logo=opengl&logoColor=white)
![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux-lightgrey)
![Assets](https://img.shields.io/badge/External%20Assets-None%20(100%25%20Procedural)-success)

**Street Hoops 3D** is a 1v1 half-court streetball game written in C++ using **OpenGL** and **GLUT/freeglut**. Every visual element—from the hardwood court and animated crowd to the players, hoop net, and LED ribbons—is generated procedurally using OpenGL primitives with **zero external textures, models, or audio files**.

---
 
## Table of Contents

- [Features](#features)
- [Gameplay & Rules](#gameplay--rules)
- [Controls](#controls)
- [AI Difficulty Levels](#ai-difficulty-levels)
- [Technical Architecture](#technical-architecture)
- [Project Requirements Mapping](#project-requirements-mapping)
- [Build & Run Instructions](#build--run-instructions)
- [Configuration](#configuration)
- [Repository Structure](#repository-structure)

---

## Features

* **100% Procedural 3D Arena**
  * Staggered hardwood court planks, painted key, 3-point arc, and floor logo compiled into static OpenGL display lists for smooth performance.
  * Checkerboard apron, tiered stadium seating, striped/diamond walls, ceiling light panels, and animated LED chevron ribbon boards.
  * Dynamic crowd mosaic that bounces and raises its arms as game excitement rises.
  * Overhead **jumbotron** displaying the title on the menu and live scores, game clock, and overtime status during gameplay.
* **Articulated 3D Players & Ball**
  * Players constructed from 30+ primitives (cylinders, spheres, tori, boxes) with jersey numbers, headbands, socks, shoes, and dynamic arm poses for dribbling, shooting, dunking, defending, and reaching for steals.
  * Basketball with procedural seam lines (orthogonal tori), spin, flight trail, ground shadows, and rim/backboard collision physics.
  * Glass backboard with transparency (`glDepthMask`) and a 4-ring diamond-mesh net that sways on makes.
* **Physics-Based Shooting & Effects**
  * Parabolic shot solver that computes initial velocity so a perfect release drops directly through the rim center.
  * Multi-step (`5` sub-steps/frame) collision detection against the rim torus, backboard, and court boundaries.
  * Confetti particle bursts on scores, screen shake on dunks/steals/blocks, flash effects, and a dynamic following perspective camera.

---

## Gameplay & Rules

| Rule | Detail |
| :--- | :--- |
| **Game Clock** | **2:00** (120 seconds) regulation time; tied games go to **30-second overtime** |
| **Shot Clock** | **12 seconds** per possession; violation results in a turnover and **-1 point** |
| **Scoring** | **+2 points** inside the arc, **+3 points** beyond the 3-point arc (6.75 m radius / 6.6 m corners) |
| **Swish Bonus** | **+1 bonus point** for a perfect-release shot that goes in without touching the rim |
| **Check Ball / Clear Rule** | After a defensive rebound or steal, you must **clear the ball beyond the 3-point arc** before scoring counts |
| **Finishes** | Pressing `SPACE` near the rim triggers a **layup**, or a **slam dunk** if moving fast toward the hoop |
| **Defense** | Jump to **block shots/dunks** or grab rebounds, and time **steal attempts** (missed reaches cause a brief stumble)[cite: 5] |

---

## Controls

| Input | Action |
| :--- | :--- |
| `W` `A` `S` `D` or **Arrow Keys** | Move player (menu navigation on menus) |
| `SPACE` *(hold & release)* | Jump shot — release when the meter is in the **green zone** |
| `SPACE` *(near the rim)* | Layup, or slam dunk when running in |
| `SPACE` *(on defense)* | Jump to block or rebound |
| `E` or `F` | Attempt a steal |
| `P` or `ESC` | Pause / Resume (or go back in menus) |
| **Mouse / Enter** | Navigate and activate menu buttons[cite: 5] |

---

## AI Difficulty Levels

Select between three difficulty tiers from the main menu. Each adjusts the CPU's movement speed, shot-timing noise, steal probability, shot-contest likelihood, and defensive reaction speed:

| Difficulty | Speed | Timing Noise | Steal Chance | Contest Chance | Reaction Rate |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **EASY** | 3.9 | 0.17 | 12% | 30% | 2.5 |
| **NORMAL** | 4.5 | 0.11 | 22% | 55% | 4.0 |
| **HARD** | 5.0 | 0.06 | 32% | 80% | 6.5[cite: 5] |

---

## Technical Architecture

* **Single-File C++ Design (`main.cpp`):** Cleanly separated into constants, structs, geometry/text helpers, display-list scenery builders, player/ball rendering, game rules, AI logic, physics, HUD/menu UI, and GLUT callbacks.
* **Rendering Pipeline:** Fixed-function OpenGL with dual lighting (`GL_LIGHT0` + `GL_LIGHT1`), smooth shading, linear atmospheric fog, alpha blending, specular highlights on the rim and basketball, and optional MSAA (`USE_MSAA`).
* **State Machine:** Four game states — `MENU`, `PLAYING`, `PAUSED`, and `GAMEOVER` (with end-game box score tracking FG, 3PT, steals, and blocks).
* **Frame Timing:** Driven by `glutTimerFunc(16, ...)` with clamped delta time (`dt <= 0.05s`) for stable physics[cite: 5].

---

## Project Requirements Mapping

| # | Requirement | Implementation |
| :-: | :--- | :--- |
| 1 | **Timer** | Game clock + 12s shot clock (`drawHUD`) |
| 2 | **Score Display** | HUD scoreboard + arena jumbotron (`drawHUD`, `drawJumbotron`) |
| 3 | **Patterned Background** | Procedural wood floor, checkerboard apron, animated LED boards, striped/diamond walls, crowd mosaic |
| 4 | **Player Object** | `drawPlayer()` — 30+ primitives, animated and moved with `WASD`/Arrows |
| 5 | **Main Menu** | OpenGL-rendered buttons (*Start Game, Difficulty, Controls, Exit*) via mouse or keyboard |
| 6 | **Interactive Score / Timer** | +2/+3 baskets, +1 swish bonus, -1 shot-clock violation, overtime on tie, shot-clock turnovers |
| 7 | **3D Gameplay** | Perspective camera following the player inside a 3D arena[cite: 5] |

---

## Build & Run Instructions

### Windows (Code::Blocks + freeglut)
1. Create or open a GLUT/Console C++ project and add `main.cpp`.
2. Go to **Project → Build options → Linker settings → Link libraries** and add:
   ```text
   freeglut
   opengl32
   glu32
