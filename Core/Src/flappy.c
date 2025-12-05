/*
 * flappy.c  -- improved collision (circle vs rect) + snappier flap
 *
 * Replace Core/Src/flappy.c with this file.
 */

#include "flappy.h"
#include "lcd.h"
#include "button.h"
#include "software_timer.h"
#include "main.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdint.h>

/* Screen */
#define SCREEN_W  (lcddev.width)
#define SCREEN_H  (lcddev.height)

/* Playfield uses full screen */
#define GAME_W    SCREEN_W
#define GAME_H    SCREEN_H

/* Button mapping */
#define FLAP_BUTTON_IDX 0   // change if your flap button is mapped elsewhere

/* Bird visual */
#define BIRD_X_POS    60
#define BIRD_RADIUS   9
#define BIRD_W        (BIRD_RADIUS*2)
#define BIRD_H        (BIRD_RADIUS*2)

/* Gap limits (tweak) */
#define PIPE_GAP_HEIGHT   70
#define GAP_MIN_Y   50
#define GAP_MAX_Y   (SCREEN_H - 50 - PIPE_GAP_HEIGHT)

/* Physics (tweak for feel) */
static float birdY;
static float birdVelocity;
/* stronger flap and instant nudge for more immediate control */
const float GRAVITY = 1.0f;
/* make flap stronger (more negative) to send bird up quickly */
const float FLAP_STRENGTH = -5.2f;
/* small instantaneous position adjustment (negative -> move up) for immediate feel */
const float FLAP_INSTANT = -4.0f;

/* Pipes */
#define PIPE_WIDTH        14
#define PIPE_SPACING      120
#define NUM_PIPES         5
static float PIPE_SPEED = 2.4f;    // pixels per frame (tweak)
typedef struct { float x; int gapY; uint8_t scored; } Pipe;
static Pipe pipes[NUM_PIPES];

/* Clouds (simple) */
#define NUM_CLOUDS 3
typedef struct { int x; int y; int w; } Cloud;
static Cloud clouds[NUM_CLOUDS];
static int CLOUD_SPEED = 1;

/* Animation */
static uint8_t isFrameOne = 1;
static int animationCounter = 0;
static const int ANIM_RATE = 6;

/* Game state */
typedef enum { MENU, PLAYING, GAME_OVER } GameState;
static GameState gameState = MENU;
static int score = 0;
static int highScore = 0;
extern APP_STATE app_state;
/* Input state (two modes): debounced for menu, immediate edge for playing */
static uint8_t lastButtonDebounced = 0;   // for MENU / GAME_OVER (debounced)
static uint8_t lastButtonFast = 0;        // for PLAYING (fast edge)

/* Previous positions for minimal redraw */
static int prevBirdY = -1000;
static int prevBirdX = -1000;
static int prevPipeX[NUM_PIPES];
static int prevCloudX[NUM_CLOUDS];

/* Color choices */
#define GAME_BG_COLOR LIGHTBLUE
#define CLOUD_COLOR   WHITE
#define BIRD_COLOR    YELLOW
#define BIRD_BELLY    LGRAY
#define BIRD_BEAK     RED
#define PIPE_COLOR    GREEN
#define PIPE_LIP_COLOR GBLUE
#define UI_COLOR      BLACK

/* Small helper */
extern void menu_display_init(void);
static inline int clamp_i(int v, int lo, int hi) { if (v<lo) return lo; if (v>hi) return hi; return v; }

/* Erase rectangle (clamped) using GAME_BG_COLOR */
static void erase_rect_clamp(int x0,int y0,int x1,int y1) {
    if (x1 < 0 || y1 < 0 || x0 >= SCREEN_W || y0 >= SCREEN_H) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    lcd_fill(x0, y0, x1+1, y1+1, GAME_BG_COLOR);
}

/* Improved bird draw: filled circle body, lighter belly, eye, beak and wing */
static void drawBirdImproved(int x, int y, uint8_t frame) {
    if (prevBirdY >= 0) {
        int ex0 = prevBirdX - BIRD_RADIUS - 4;
        int ey0 = prevBirdY - BIRD_RADIUS - 4;
        int ex1 = prevBirdX + BIRD_RADIUS + 4;
        int ey1 = prevBirdY + BIRD_RADIUS + 4;
        erase_rect_clamp(ex0, ey0, ex1, ey1);
    }

    /* body (outer) */
    lcd_draw_circle(x, y, BIRD_COLOR, BIRD_RADIUS, 1);

    /* belly (smaller filled circle for contrast) */
    lcd_draw_circle(x - 1, y + 2, BIRD_BELLY, BIRD_RADIUS - 3, 1);

    /* eye (small filled point) */
    lcd_draw_circle(x + 3, y - 2, UI_COLOR, 2, 1);

    /* beak (small triangle/rect) */
    lcd_fill(x + BIRD_RADIUS - 1, y - 1, x + BIRD_RADIUS + 4, y + 1, BIRD_BEAK);

    /* wing: alternate position for flapping */
    if (frame) {
        lcd_fill(x - 6, y - 2, x - 2, y + 2, UI_COLOR);
    } else {
        lcd_fill(x - 6, y + 1, x - 2, y + 5, UI_COLOR);
    }

    prevBirdX = x;
    prevBirdY = y;
}

/* Draw pipe (erase old region then draw new) */
static void drawPipeAt(int idx, int x) {
    int gapY = pipes[idx].gapY;
    int w = PIPE_WIDTH;
    int lipH = 6;

    /* erase previous pipe using GAME_BG_COLOR */
    int oldx = prevPipeX[idx];
    if (oldx >= -w && oldx <= SCREEN_W) {
        erase_rect_clamp(oldx - 4, 0, oldx + w + 4, SCREEN_H - 1);
    }

    /* draw upper pipe */
    if (x + w >= 0 && x <= SCREEN_W) {
        lcd_fill(x, 0, x + w - 1, gapY - 1, PIPE_COLOR);
        lcd_fill(x - 3, gapY - lipH, x + w + 3, gapY - 1, PIPE_LIP_COLOR);

        /* lower pipe */
        lcd_fill(x, gapY + PIPE_GAP_HEIGHT, x + w - 1, SCREEN_H - 1, PIPE_COLOR);
        lcd_fill(x - 3, gapY + PIPE_GAP_HEIGHT, x + w + 3, gapY + PIPE_GAP_HEIGHT + lipH - 1, PIPE_LIP_COLOR);
    }

    prevPipeX[idx] = x;
}

/* Draw cloud (erases old, draws new) - simple rectangle-like clouds */
static void drawCloudAt(int idx, int x) {
    int w = clouds[idx].w;
    int y = clouds[idx].y;

    int oldx = prevCloudX[idx];
    if (oldx >= -w && oldx <= SCREEN_W) {
        erase_rect_clamp(oldx - 3, y - 3, oldx + w + 3, y + 8);
    }

    if (x + w >= 0 && x <= SCREEN_W) {
        lcd_fill(x, y, x + w - 1, y + 5, CLOUD_COLOR);
    }

    prevCloudX[idx] = x;
}

/* Button helpers */
static uint8_t button_debounced(uint8_t idx) {
    if (idx >= 16) return 0;
    return (button_count[idx] > 3) ? 1 : 0;
}
static uint8_t button_fast(uint8_t idx) {
    if (idx >= 16) return 0;
    return (button_count[idx] > 0) ? 1 : 0;
}

/* ---------- NEW: Accurate circle vs rectangle collision ---------- */
/* Check whether a circle (cx,cy,r) intersects rectangle (rx,ry,rw,rh)
   rectangle origin at top-left, height downward.
*/
static int circle_rect_collision(int cx, int cy, int r, int rx, int ry, int rw, int rh) {
    // find closest point on rect to circle center
    int closestX = cx;
    if (closestX < rx) closestX = rx;
    if (closestX > rx + rw) closestX = rx + rw;
    int closestY = cy;
    if (closestY < ry) closestY = ry;
    if (closestY > ry + rh) closestY = ry + rh;
    int dx = cx - closestX;
    int dy = cy - closestY;
    return (dx*dx + dy*dy) <= (r * r);
}

/* Core update: clouds drawn before pipes so they are underneath */
static void updateGameFast(void) {
    animationCounter++;
    if (animationCounter >= ANIM_RATE) {
        isFrameOne = !isFrameOne;
        animationCounter = 0;
    }

    birdVelocity += GRAVITY;
    birdY += birdVelocity;
    int birdDrawY = (int)round(birdY);
    birdDrawY = clamp_i(birdDrawY, BIRD_RADIUS, SCREEN_H - 1 - BIRD_RADIUS);

    /* clouds first (below pipes) */
    for (int i = 0; i < NUM_CLOUDS; i++) {
        int oldx = clouds[i].x;
        clouds[i].x -= CLOUD_SPEED;
        if (clouds[i].x < -clouds[i].w) {
            clouds[i].x = SCREEN_W;
            clouds[i].y = (rand() % 40) + 10;
            clouds[i].w = (rand() % 32) + 12;
        }
        if (clouds[i].x != oldx) drawCloudAt(i, clouds[i].x);
    }

    /* pipes after clouds (so pipes are on top) */
    for (int i = 0; i < NUM_PIPES; i++) {
        int oldx = (int)round(pipes[i].x);
        pipes[i].x -= PIPE_SPEED;
        int newx = (int)round(pipes[i].x);

        if (newx != oldx) drawPipeAt(i, newx);

        if (pipes[i].x < -PIPE_WIDTH - 10) {
            int last = (i + NUM_PIPES - 1) % NUM_PIPES;
            pipes[i].x = pipes[last].x + PIPE_SPACING;
            pipes[i].gapY = GAP_MIN_Y + rand() % (GAP_MAX_Y - GAP_MIN_Y);
            pipes[i].scored = 0;
            drawPipeAt(i, (int)round(pipes[i].x));
        }

        /* scoring */
        if (!pipes[i].scored && pipes[i].x + PIPE_WIDTH < BIRD_X_POS) {
            score++;
            pipes[i].scored = 1;
        }

        /* --- USE CIRCLE-RECT COLLISION TEST INSTEAD OF BOX CHECK --- */
        // pipe upper rect: (pipes[i].x, 0) size (PIPE_WIDTH, gapY)
        // pipe lower rect: (pipes[i].x, gapY + PIPE_GAP_HEIGHT) size (PIPE_WIDTH, SCREEN_H - (gapY + PIPE_GAP_HEIGHT))
        int px = (int)round(pipes[i].x);
        int gapY = pipes[i].gapY;
        // upper rect collision
        if (circle_rect_collision(BIRD_X_POS, birdDrawY, BIRD_RADIUS, px, 0, PIPE_WIDTH, gapY)) {
            gameState = GAME_OVER;
            if (score > highScore) highScore = score;
        }
        // lower rect collision
        if (circle_rect_collision(BIRD_X_POS, birdDrawY, BIRD_RADIUS, px, gapY + PIPE_GAP_HEIGHT, PIPE_WIDTH, SCREEN_H - (gapY + PIPE_GAP_HEIGHT))) {
            gameState = GAME_OVER;
            if (score > highScore) highScore = score;
        }
    }

    /* bounds (top/bottom) using circle test vs edges */
    if (birdY + BIRD_RADIUS >= SCREEN_H - 1 || birdY - BIRD_RADIUS <= 1) {
        gameState = GAME_OVER;
        if (score > highScore) highScore = score;
    }

    /* finally draw bird */
    drawBirdImproved(BIRD_X_POS, birdDrawY, isFrameOne);

    /* update score UI */
    lcd_show_int_num(SCREEN_W - 60, 8, (uint16_t)score, 3, UI_COLOR, GAME_BG_COLOR, 16);
}

/* Public interface */

void flappy_init(void) {
    srand((unsigned)(timer4_flag ? timer4_flag : 1));

    birdY = SCREEN_H / 2.0f;
    birdVelocity = 0.0f;
    score = 0;
    isFrameOne = 1;
    animationCounter = 0;
    gameState = MENU;

    for (int i = 0; i < NUM_PIPES; i++) {
        pipes[i].x = (float)(SCREEN_W + 40 + i * PIPE_SPACING);
        pipes[i].gapY = GAP_MIN_Y + rand() % (GAP_MAX_Y - GAP_MIN_Y);
        pipes[i].scored = 0;
        prevPipeX[i] = -1000;
    }

    for (int i = 0; i < NUM_CLOUDS; i++) {
        clouds[i].x = (rand() % SCREEN_W);
        clouds[i].y = (rand() % 40) + 10;
        clouds[i].w = (rand() % 28) + 12;
        prevCloudX[i] = -1000;
    }

    prevBirdX = -1000;
    prevBirdY = -1000;

    lastButtonDebounced = 0;
    lastButtonFast = 0;

    /* draw menu with GAME_BG_COLOR (not project-wide BACKGROUND_COLOR) */
    lcd_clear(GAME_BG_COLOR);
    lcd_show_string(30, SCREEN_H/2 - 20, "FLAPPY BIRD", UI_COLOR, GAME_BG_COLOR, 24, 0);
    lcd_show_string(40, SCREEN_H/2 + 10, "Press button to start", UI_COLOR, GAME_BG_COLOR, 16, 0);
}

/* Called by main when timer tick occurs */
void flappy_process(void) {
    /* we use debounced input for menu/game-over and fast input for playing */
    uint8_t debounced = button_debounced(FLAP_BUTTON_IDX);
    uint8_t fast = button_fast(FLAP_BUTTON_IDX);

    /* detect edges appropriately */
    //uint8_t justPressedMenu = (debounced && !lastButtonDebounced) ? 1 : 0;
    lastButtonDebounced = debounced;

    uint8_t justPressedFast = (fast && !lastButtonFast) ? 1 : 0;
    lastButtonFast = fast;

    switch (gameState) {
        case MENU:
            if (button_fast(FLAP_BUTTON_IDX)) {
                /* reset & start */
                birdY = SCREEN_H / 2.0f;
                birdVelocity = 0;
                score = 0;
                isFrameOne = 1;
                for (int i = 0; i < NUM_PIPES; i++) {
                    pipes[i].x = (float)(SCREEN_W + 40 + i * PIPE_SPACING);
                    pipes[i].gapY = GAP_MIN_Y + rand() % (GAP_MAX_Y - GAP_MIN_Y);
                    pipes[i].scored = 0;
                    prevPipeX[i] = -1000;
                }
                for (int i = 0; i < NUM_CLOUDS; i++) {
                    clouds[i].x = (rand() % SCREEN_W);
                    clouds[i].y = (rand() % 40) + 10;
                    clouds[i].w = (rand() % 28) + 12;
                    prevCloudX[i] = -1000;
                }
                prevBirdX = -1000;
                prevBirdY = -1000;
                lcd_clear(GAME_BG_COLOR);
                gameState = PLAYING;
            }
            break;

        case PLAYING:
            /* fast edge detect used for gameplay (no heavy debounce) */
            if (justPressedFast) {
                /* snappier flap: set velocity and apply a small immediate y-nudge so tap feels instant */
                birdVelocity = FLAP_STRENGTH;
                birdY += FLAP_INSTANT; // negative value moves bird up immediately
            }
            updateGameFast();
            break;

        case GAME_OVER:
            /* show game over once */
            lcd_show_string(SCREEN_W/2 - 60, SCREEN_H/2 - 20, "GAME OVER", UI_COLOR, GAME_BG_COLOR, 24, 0);
            {
                char buf[32];
                sprintf(buf, "Score: %d", score);
                lcd_show_string(SCREEN_W/2 - 40, SCREEN_H/2 + 10, buf, UI_COLOR, GAME_BG_COLOR, 16, 0);
                sprintf(buf, "Best: %d", highScore);
                lcd_show_string(SCREEN_W/2 - 40, SCREEN_H/2 + 30, buf, UI_COLOR, GAME_BG_COLOR, 16, 0);
                lcd_show_string(SCREEN_W/2 - 70, SCREEN_H/2 + 50, "E = Back to Menu", UI_COLOR, GAME_BG_COLOR, 16, 0);
            }
      	  if (is_button_enter()) {
      		  	  	app_state = STATE_MENU;
      	            menu_display_init();
      	            HAL_Delay(300);
      	            return;
      	        }
            if (button_fast(FLAP_BUTTON_IDX)) { // use debounced input to go back to menu
                lcd_clear(GAME_BG_COLOR);
//                lcd_show_string(30, SCREEN_H/2 - 20, "FLAPPY BIRD", UI_COLOR, GAME_BG_COLOR, 24, 0);
//                lcd_show_string(40, SCREEN_H/2 + 10, "Press button to start", UI_COLOR, GAME_BG_COLOR, 16, 0);
                gameState = MENU;
                lastButtonDebounced = 0;
                lastButtonFast = 0;
            }

            break;
    }
}
