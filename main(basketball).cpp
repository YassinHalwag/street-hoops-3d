/*
 * ============================================================================
 *  STREET HOOPS 3D  -  a 1 v 1 streetball game in OpenGL + GLUT/freeglut (C++)
 * ============================================================================
 *
 *  Everything in the game is built from OpenGL primitives: cubes, spheres,
 *  cylinders, tori, cones, quads, lines and the GLUT fonts. No textures or files.
 *
 *  BUILD (Code::Blocks, Windows, freeglut)
 *    Project -> Build options -> Linker settings -> Link libraries:
 *        freeglut   opengl32   glu32        (use glut32 instead of freeglut
 *                                            if you installed classic GLUT)
 *  BUILD (Linux)
 *    g++ main.cpp -o hoops -lglut -lGLU -lGL
 *
 *  CONTROLS
 *    W A S D / Arrow keys .... move
 *    SPACE (hold, release) ... jump shot: let go when the meter is in the green
 *    SPACE near the rim ...... layup (or a dunk if you are running in)
 *    SPACE on defense ........ jump to block / rebound
 *    E or F .................. steal attempt
 *    P or ESC ................ pause
 *
 *  PROJECT REQUIREMENTS -> WHERE THEY ARE
 *    1 Timer ............... game clock + shot clock (drawHUD)
 *    2 Score display ....... HUD scoreboard + arena jumbotron (drawHUD, drawJumbotron)
 *    3 Patterned background  procedural wood floor, checker apron, animated LED
 *                            boards, striped/diamond walls, crowd mosaic
 *    4 Player object ....... drawPlayer(): 30+ primitives, moved with WASD/arrows
 *    5 Main menu ........... OpenGL-rendered buttons: Start Game, Difficulty,
 *                            Controls, Exit (mouse or keyboard)
 *    6 Interactive score / timer:  +2 / +3 per basket, +1 swish bonus,
 *                            -1 for a shot-clock violation; the game clock ends
 *                            the game (tie -> overtime), the shot clock forces turnovers
 *    7 3D gameplay ......... perspective camera that follows the player in a 3D arena
 * ============================================================================
 */

#include <GL/glut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>
#include <string>
#include <vector>

// Set to 0 if the window fails to open on an old graphics card.
#define USE_MSAA 1
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

// ----------------------------------------------------------------------------
//  Constants (metres, seconds). X = left/right, Y = up, Z = toward the camera.
// ----------------------------------------------------------------------------
const float PI = 3.14159265f;
const float GRAV = 9.8f;

const float COURT_HW = 7.5f;          // half court width
const float BASE_Z = -7.0f;           // baseline
const float MID_Z = 7.0f;             // half-court line

const float RIM_X = 0.0f, RIM_Y = 3.05f, RIM_Z = -5.425f;
const float RIM_R = 0.23f, RIM_TUBE = 0.02f;
const float BOARD_Z = -5.8f, BOARD_HW = 0.9f, BOARD_Y0 = 2.9f, BOARD_Y1 = 3.95f;
const float BALL_R = 0.12f;
const float THREE_R = 6.75f, CORNER_X = 6.6f;

const float GAME_LEN = 120.0f;        // 2 minute game
const float SHOT_CLOCK = 12.0f;
const float OT_LEN = 30.0f;

const float CHARGE_TIME = 0.85f;      // time for the shot meter to fill
const float IDEAL = 0.85f;            // centre of the green zone
const float PERFECT_W = 0.07f;        // half width of the green zone

enum GameState { MENU, PLAYING, PAUSED, GAMEOVER };
enum BallState { HELD, FLIGHT, LOOSE };
enum ButtonId { BTN_START, BTN_DIFF, BTN_CONTROLS, BTN_EXIT, BTN_RESUME, BTN_MENU, BTN_AGAIN };

struct Difficulty { const char* name; float speed, noise, steal, contest, react; };
Difficulty DIFFS[3] = {
    { "EASY",   3.9f, 0.17f, 0.12f, 0.30f, 2.5f },
    { "NORMAL", 4.5f, 0.11f, 0.22f, 0.55f, 4.0f },
    { "HARD",   5.0f, 0.06f, 0.32f, 0.80f, 6.5f }
};

// ----------------------------------------------------------------------------
//  Game objects
// ----------------------------------------------------------------------------
struct Player {
    float x, y, z, vx, vy, vz, facing;
    float moveAmt, animT;
    float jr, jg, jb;       // jersey
    float sr, sg, sb;       // skin
    float hr, hg, hb;       // hair
    int number, score;
    bool charging, dunking;
    float charge, stealCD, grabCD, reachT, shootPose, stumbleT;
    int fga, fgm, tpm, steals, blocks;
    bool grounded() const { return y <= 0.0001f; }
};

struct Ball {
    float x, y, z, vx, vy, vz;
    BallState st;
    int owner;
    float spin, dribPh;
    bool shotLive;
    int shooter;
    bool shotThree, shotPerfect, shotCounts, touchedRim, layup, dunk;
    float flightT;
    bool blockRolled[2];
    float trail[16][3];
    int trailN;
};

struct Particle { float x, y, z, vx, vy, vz, life, maxLife, r, g, b; };
struct Fan { float x, y, z, sr, sg, sb, hr, hg, hb, phase; };
struct Button { float x, y, w, h; std::string label; int id; };

Player pl[2];                 // 0 = you, 1 = CPU
Ball ball;
std::vector<Particle> parts;
std::vector<Fan> fans;
std::vector<Button> buttons;

GameState gstate = MENU;
int winW = 1280, winH = 720;
int difficulty = 1;

float gameTime = GAME_LEN, shotClock = SHOT_CLOCK;
float freezeT = 0, scoreDelay = 0, buzzerT = 0;
bool buzzer = false, overtime = false;
int possTeam = 0, pendingCheck = -1;
bool needsClear = false;

float shakeT = 0, excite = 0, netSwing = 0, flashT = 0;
float camX = 0, camY = 6, camZ = 14, lookX = 0, lookY = 1.5f, lookZ = -2;
float menuT = 0, globalT = 0;

bool keyDown[256], specDown[256];
bool spaceHeld = false, spacePressed = false, stealPressed = false;
bool showControls = false;
int selBtn = 0;

std::string bigMsg, bigSub, subMsg;
float bigMsgT = 0, subMsgT = 0, bigR = 1, bigG = 1, bigB = 1;

float aiDecT = 0, aiTX = 0, aiTZ = 0, aiTargetCharge = IDEAL, aiJumpAt = 0.6f;
bool aiContestRolled = false, aiWillContest = false;
float aiGuardX = 0, aiGuardZ = 0;      // lagged spot the CPU defender is trying to reach

GLUquadricObj* quad = 0;
GLuint listCourt = 0, listArena = 0;
GLdouble mvMat[16], prMat[16];
GLint viewport[4];
int lastMs = 0;

// ----------------------------------------------------------------------------
//  Small helpers
// ----------------------------------------------------------------------------
float frand() { return rand() / (float)RAND_MAX; }
float frange(float a, float b) { return a + (b - a) * frand(); }
float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float minf(float a, float b) { return a < b ? a : b; }
float maxf(float a, float b) { return a > b ? a : b; }
float hdist(float x0, float z0, float x1, float z1) { float dx = x1 - x0, dz = z1 - z0; return sqrtf(dx * dx + dz * dz); }
float angleTo(float fx, float fz, float tx, float tz) { return atan2f(tx - fx, tz - fz); }

float hash2(int x, int y) {
    unsigned int h = (unsigned int)x * 374761393u + (unsigned int)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFF) / 65535.0f;
}

bool isThree(float x, float z) {
    float cornerZ = RIM_Z + sqrtf(THREE_R * THREE_R - CORNER_X * CORNER_X);
    if (z < cornerZ) return fabsf(x) > CORNER_X;
    return hdist(x, z, RIM_X, RIM_Z) > THREE_R;
}

void showMsg(const char* s, float r, float g, float b, const char* sub = "") {
    bigMsg = s; bigSub = sub; bigMsgT = 1.8f; bigR = r; bigG = g; bigB = b;
}
void setSub(const char* s) { subMsg = s; subMsgT = 1.8f; }

void specOn() {
    GLfloat s[] = { 0.7f, 0.7f, 0.7f, 1 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, s);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 48.0f);
}
void specOff() {
    GLfloat s[] = { 0, 0, 0, 1 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, s);
}

// ----------------------------------------------------------------------------
//  Geometry helpers
// ----------------------------------------------------------------------------
void box(float cx, float cy, float cz, float sx, float sy, float sz) {
    glPushMatrix();
    glTranslatef(cx, cy, cz);
    glScalef(sx, sy, sz);
    glutSolidCube(1.0);
    glPopMatrix();
}
void boxMM(float x0, float y0, float z0, float x1, float y1, float z1) {
    box((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f, fabsf(x1 - x0), fabsf(y1 - y0), fabsf(z1 - z0));
}
void floorQuad(float x0, float z0, float x1, float z1, float y) {   // call inside glBegin(GL_QUADS)
    glNormal3f(0, 1, 0);
    glVertex3f(x0, y, z0); glVertex3f(x0, y, z1); glVertex3f(x1, y, z1); glVertex3f(x1, y, z0);
}
void lineSeg(float x0, float z0, float x1, float z1, float w, float y) {
    float dx = x1 - x0, dz = z1 - z0, l = sqrtf(dx * dx + dz * dz);
    float nx = -dz / l * w * 0.5f, nz = dx / l * w * 0.5f;
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glVertex3f(x0 + nx, y, z0 + nz); glVertex3f(x1 + nx, y, z1 + nz);
    glVertex3f(x1 - nx, y, z1 - nz); glVertex3f(x0 - nx, y, z0 - nz);
    glEnd();
}
void arcLine(float cx, float cz, float r, float a0, float a1, float w, float y, int seg) {
    glBegin(GL_QUAD_STRIP);
    glNormal3f(0, 1, 0);
    for (int i = 0; i <= seg; i++) {
        float a = a0 + (a1 - a0) * i / seg, s = sinf(a), c = cosf(a);
        glVertex3f(cx + s * (r - w * 0.5f), y, cz + c * (r - w * 0.5f));
        glVertex3f(cx + s * (r + w * 0.5f), y, cz + c * (r + w * 0.5f));
    }
    glEnd();
}

// ----------------------------------------------------------------------------
//  Text helpers
// ----------------------------------------------------------------------------
void bitmapText(float x, float y, const std::string& s, void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (size_t i = 0; i < s.size(); i++) glutBitmapCharacter(font, s[i]);
}
int bitmapWidth(const std::string& s, void* font = GLUT_BITMAP_HELVETICA_18) {
    int w = 0;
    for (size_t i = 0; i < s.size(); i++) w += glutBitmapWidth(font, s[i]);
    return w;
}
void bitmapCentered(float cx, float y, const std::string& s, void* font = GLUT_BITMAP_HELVETICA_18) {
    bitmapText(cx - bitmapWidth(s, font) * 0.5f, y, s, font);
}
float strokeWidth(const char* s) {
    float w = 0;
    for (const char* c = s; *c; c++) w += glutStrokeWidth(GLUT_STROKE_ROMAN, *c);
    return w;
}
void strokeText(float x, float y, float h, const char* s, float lw) {
    float sc = h / 119.05f;
    glLineWidth(lw);
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(sc, sc, sc);
    for (const char* c = s; *c; c++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *c);
    glPopMatrix();
}
void strokeCentered(float cx, float y, float h, const char* s, float lw) {
    strokeText(cx - strokeWidth(s) * h / 119.05f * 0.5f, y, h, s, lw);
}
// Thick text with a dark outline, for titles and big messages.
void strokeOutlined(float cx, float y, float h, const char* s, float lw, float r, float g, float b, float a) {
    glColor4f(0, 0, 0, 0.65f * a);
    strokeCentered(cx + 3, y - 3, h, s, lw + 5);
    glColor4f(r, g, b, a);
    strokeCentered(cx, y, h, s, lw);
}

// ----------------------------------------------------------------------------
//  2D drawing helpers
// ----------------------------------------------------------------------------
void begin2D() {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, winW, 0, winH);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG);
}
void end2D() {
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glEnable(GL_DEPTH_TEST);
}
void rect2D(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
void gradRect(float x, float y, float w, float h, float r0, float g0, float b0, float a0,
              float r1, float g1, float b1, float a1) {
    glBegin(GL_QUADS);
    glColor4f(r0, g0, b0, a0); glVertex2f(x, y); glVertex2f(x + w, y);
    glColor4f(r1, g1, b1, a1); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
void roundRect(float x, float y, float w, float h, float r, bool fill) {
    float cx[4] = { x + w - r, x + r, x + r, x + w - r };
    float cy[4] = { y + h - r, y + h - r, y + r, y + r };
    glBegin(fill ? GL_POLYGON : GL_LINE_LOOP);
    for (int c = 0; c < 4; c++)
        for (int i = 0; i <= 6; i++) {
            float a = (c * 90.0f + i * 15.0f) * PI / 180.0f;
            glVertex2f(cx[c] + cosf(a) * r, cy[c] + sinf(a) * r);
        }
    glEnd();
}
void circle2D(float cx, float cy, float r) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= 20; i++) { float a = i * 2 * PI / 20; glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r); }
    glEnd();
}

// ----------------------------------------------------------------------------
//  Static scenery (display lists): court floor and arena
// ----------------------------------------------------------------------------
void buildCourtList() {
    listCourt = glGenLists(1);
    glNewList(listCourt, GL_COMPILE);
    glEnable(GL_LIGHTING);

    // Checkerboard apron around the court (procedural pattern)
    glBegin(GL_QUADS);
    for (int i = -20; i < 20; i++)
        for (int j = -20; j < 20; j++) {
            float v = hash2(i, j) * 0.03f;
            if ((i + j) & 1) glColor3f(0.10f + v, 0.11f + v, 0.19f + v);
            else             glColor3f(0.14f + v, 0.15f + v, 0.26f + v);
            floorQuad((float)i, (float)j, (float)i + 1, (float)j + 1, -0.02f);
        }
    glEnd();

    // Hardwood: staggered planks with random tone per board
    glBegin(GL_QUADS);
    const float pw = 0.25f;
    int strips = (int)(17.0f / pw);
    for (int s = 0; s < strips; s++) {
        float x0 = -8.5f + s * pw, x1 = x0 + pw;
        float z = -8.0f - hash2(s, 99) * 2.4f;
        int b = 0;
        while (z < 8.0f) {
            float z1 = z + 2.4f;
            float za = maxf(z, -8.0f), zb = minf(z1, 8.0f);
            float v = hash2(s, b), r = 0.62f + v * 0.1f, g = 0.42f + v * 0.07f, bl = 0.24f + v * 0.05f;
            if (hash2(b, s) > 0.8f) { r *= 0.88f; g *= 0.86f; bl *= 0.85f; }
            if (s % 2) { r *= 0.97f; g *= 0.97f; bl *= 0.97f; }
            glColor3f(r, g, bl);
            floorQuad(x0, za, x1, zb, 0.0f);
            z = z1; b++;
        }
    }
    glEnd();

    // Out-of-bounds band and painted key
    glBegin(GL_QUADS);
    glColor3f(0.12f, 0.22f, 0.5f);
    floorQuad(-8.5f, -8.0f, 8.5f, BASE_Z, 0.01f);
    floorQuad(-8.5f, MID_Z, 8.5f, 8.0f, 0.01f);
    floorQuad(-8.5f, BASE_Z, -COURT_HW, MID_Z, 0.01f);
    floorQuad(COURT_HW, BASE_Z, 8.5f, MID_Z, 0.01f);
    glColor3f(0.78f, 0.25f, 0.12f);
    floorQuad(-2.45f, BASE_Z, 2.45f, -1.2f, 0.01f);
    glEnd();

    // Centre-circle dot
    glColor3f(0.78f, 0.25f, 0.12f);
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(0, 1, 0);
    glVertex3f(0, 0.01f, MID_Z);
    for (int i = 0; i <= 24; i++) { float a = PI * 0.5f + PI * i / 24; glVertex3f(sinf(a) * 0.6f, 0.01f, MID_Z + cosf(a) * 0.6f); }
    glEnd();

    // White court lines
    glColor3f(0.96f, 0.96f, 0.96f);
    const float W = 0.06f, Y = 0.02f;
    lineSeg(-COURT_HW, BASE_Z, COURT_HW, BASE_Z, W, Y);
    lineSeg(-COURT_HW, MID_Z, COURT_HW, MID_Z, W, Y);
    lineSeg(-COURT_HW, BASE_Z, -COURT_HW, MID_Z, W, Y);
    lineSeg(COURT_HW, BASE_Z, COURT_HW, MID_Z, W, Y);
    lineSeg(-2.45f, BASE_Z, -2.45f, -1.2f, W, Y);
    lineSeg(2.45f, BASE_Z, 2.45f, -1.2f, W, Y);
    lineSeg(-2.45f, -1.2f, 2.45f, -1.2f, W, Y);
    for (int k = 0; k < 3; k++) {
        float hz = -5.2f + k * 0.9f;
        lineSeg(-2.75f, hz, -2.45f, hz, W, Y);
        lineSeg(2.45f, hz, 2.75f, hz, W, Y);
    }
    arcLine(0, -1.2f, 1.8f, 0, 2 * PI, W, Y, 48);
    float ac = asinf(CORNER_X / THREE_R), zc = RIM_Z + cosf(ac) * THREE_R;
    lineSeg(-CORNER_X, BASE_Z, -CORNER_X, zc, W, Y);
    lineSeg(CORNER_X, BASE_Z, CORNER_X, zc, W, Y);
    arcLine(RIM_X, RIM_Z, THREE_R, -ac, ac, W, Y, 64);
    arcLine(RIM_X, RIM_Z, 1.25f, -PI * 0.5f, PI * 0.5f, W, Y, 24);
    arcLine(0, MID_Z, 1.8f, PI * 0.5f, PI * 1.5f, W, Y, 32);

    // Floor logo
    glDisable(GL_LIGHTING);
    glColor4f(1, 1, 1, 0.22f);
    {
        const char* logo = "STREET HOOPS";
        float sc = 0.0048f, w = strokeWidth(logo) * sc;
        glLineWidth(5);
        glPushMatrix();
        glTranslatef(-w * 0.5f, 0.015f, 5.3f);
        glRotatef(-90, 1, 0, 0);
        glScalef(sc, sc, sc);
        for (const char* c = logo; *c; c++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *c);
        glPopMatrix();
    }
    glEnable(GL_LIGHTING);
    glEndList();
}

void buildArenaList() {
    listArena = glGenLists(1);
    glNewList(listArena, GL_COMPILE);
    glEnable(GL_LIGHTING);

    // Tiered stands on four sides, with coloured seat rows
    for (int k = 0; k < 7; k++) {
        float top = 0.45f + k * 0.55f;
        float sh = (k % 2) ? 0.85f : 1.0f;
        glColor3f(0.20f * sh, 0.22f * sh, 0.30f * sh);
        boxMM(-17.0f, 0, -9.5f - (k + 1) * 0.9f, 17.0f, top, -9.5f - k * 0.9f);
        boxMM(-17.0f, 0, 9.5f + k * 0.9f, 17.0f, top, 9.5f + (k + 1) * 0.9f);
        boxMM(-10.0f - (k + 1) * 0.9f, 0, -9.5f, -10.0f - k * 0.9f, top, 9.5f);
        boxMM(10.0f + k * 0.9f, 0, -9.5f, 10.0f + (k + 1) * 0.9f, top, 9.5f);
        if (k % 2) glColor3f(0.85f, 0.32f, 0.1f); else glColor3f(0.15f, 0.3f, 0.75f);
        boxMM(-17.0f, top, -9.5f - k * 0.9f - 0.7f, 17.0f, top + 0.18f, -9.5f - k * 0.9f - 0.4f);
        boxMM(-17.0f, top, 9.5f + k * 0.9f + 0.4f, 17.0f, top + 0.18f, 9.5f + k * 0.9f + 0.7f);
        boxMM(-10.0f - k * 0.9f - 0.7f, top, -9.5f, -10.0f - k * 0.9f - 0.4f, top + 0.18f, 9.5f);
        boxMM(10.0f + k * 0.9f + 0.4f, top, -9.5f, 10.0f + k * 0.9f + 0.7f, top + 0.18f, 9.5f);
    }

    // Walls: vertical stripe panels with a diamond band (procedural pattern)
    glDisable(GL_LIGHTING);
    glBegin(GL_QUADS);
    for (int i = -9; i < 9; i++) {
        float a0 = i * 2.0f, a1 = a0 + 2.0f;
        float c = (i & 1) ? 0.075f : 0.105f;
        float rl = c * 0.8f, gl = c * 0.85f, bl = c * 1.7f;
        float rh = c * 0.4f, gh = c * 0.4f, bh = c * 0.9f;
        // back (z = -18), front (z = +18), left (x = -18), right (x = +18)
        glColor3f(rl, gl, bl); glVertex3f(a0, 0, -18); glVertex3f(a1, 0, -18);
        glColor3f(rh, gh, bh); glVertex3f(a1, 16, -18); glVertex3f(a0, 16, -18);
        glColor3f(rl, gl, bl); glVertex3f(a1, 0, 18); glVertex3f(a0, 0, 18);
        glColor3f(rh, gh, bh); glVertex3f(a0, 16, 18); glVertex3f(a1, 16, 18);
        glColor3f(rl, gl, bl); glVertex3f(-18, 0, a1); glVertex3f(-18, 0, a0);
        glColor3f(rh, gh, bh); glVertex3f(-18, 16, a0); glVertex3f(-18, 16, a1);
        glColor3f(rl, gl, bl); glVertex3f(18, 0, a0); glVertex3f(18, 0, a1);
        glColor3f(rh, gh, bh); glVertex3f(18, 16, a1); glVertex3f(18, 16, a0);
        // diamonds
        float m = a0 + 1.0f, yc = 12.2f, d = 0.8f;
        if (i & 1) glColor3f(0.45f, 0.18f, 0.06f); else glColor3f(0.06f, 0.25f, 0.4f);
        glVertex3f(m, yc - d, -17.95f); glVertex3f(m + 1, yc, -17.95f); glVertex3f(m, yc + d, -17.95f); glVertex3f(m - 1, yc, -17.95f);
        glVertex3f(m, yc - d, 17.95f); glVertex3f(m - 1, yc, 17.95f); glVertex3f(m, yc + d, 17.95f); glVertex3f(m + 1, yc, 17.95f);
        glVertex3f(-17.95f, yc - d, m); glVertex3f(-17.95f, yc, m - 1); glVertex3f(-17.95f, yc + d, m); glVertex3f(-17.95f, yc, m + 1);
        glVertex3f(17.95f, yc - d, m); glVertex3f(17.95f, yc, m + 1); glVertex3f(17.95f, yc + d, m); glVertex3f(17.95f, yc, m - 1);
    }
    // Ceiling and light panels
    glColor3f(0.03f, 0.03f, 0.06f);
    glVertex3f(-18, 16, -18); glVertex3f(18, 16, -18); glVertex3f(18, 16, 18); glVertex3f(-18, 16, 18);
    for (int i = -2; i <= 2; i++)
        for (int j = -2; j <= 2; j++) {
            float x = i * 6.0f, z = j * 6.0f;
            glColor4f(1.0f, 0.95f, 0.8f, 0.15f);
            glVertex3f(x - 1.6f, 15.96f, z - 1.6f); glVertex3f(x + 1.6f, 15.96f, z - 1.6f);
            glVertex3f(x + 1.6f, 15.96f, z + 1.6f); glVertex3f(x - 1.6f, 15.96f, z + 1.6f);
            glColor3f(1.0f, 0.96f, 0.85f);
            glVertex3f(x - 0.8f, 15.95f, z - 0.8f); glVertex3f(x + 0.8f, 15.95f, z - 0.8f);
            glVertex3f(x + 0.8f, 15.95f, z + 0.8f); glVertex3f(x - 0.8f, 15.95f, z + 0.8f);
        }
    glEnd();
    glEnable(GL_LIGHTING);
    glEndList();
}

void addFan(float x, float y, float z) {
    if (frand() < 0.12f) return;   // empty seat
    static const float shirt[6][3] = { {0.95f,0.4f,0.1f}, {0.15f,0.35f,0.85f}, {0.9f,0.9f,0.9f},
                                       {0.1f,0.1f,0.12f}, {0.95f,0.8f,0.2f}, {0.6f,0.15f,0.2f} };
    static const float skin[4][3] = { {0.55f,0.38f,0.27f}, {0.85f,0.66f,0.5f}, {0.4f,0.27f,0.18f}, {0.95f,0.78f,0.62f} };
    Fan f;
    int s = rand() % 6, k = rand() % 4;
    f.x = x; f.y = y; f.z = z;
    f.sr = shirt[s][0]; f.sg = shirt[s][1]; f.sb = shirt[s][2];
    f.hr = skin[k][0]; f.hg = skin[k][1]; f.hb = skin[k][2];
    f.phase = frand() * 2 * PI;
    fans.push_back(f);
}
void initFans() {
    fans.clear();
    for (int k = 0; k < 7; k++) {
        float top = 0.45f + k * 0.55f;
        for (float x = -16.0f; x <= 16.0f; x += 0.9f) {
            addFan(x, top, -9.5f - k * 0.9f - 0.55f);
            addFan(x, top, 9.5f + k * 0.9f + 0.55f);
        }
        for (float z = -9.0f; z <= 9.0f; z += 0.9f) {
            addFan(-10.0f - k * 0.9f - 0.55f, top, z);
            addFan(10.0f + k * 0.9f + 0.55f, top, z);
        }
    }
}

// ----------------------------------------------------------------------------
//  Dynamic scenery
// ----------------------------------------------------------------------------
void drawFans() {
    float sp = 3.0f + excite * 9.0f, amp = 0.03f + excite * 0.28f;
    for (size_t i = 0; i < fans.size(); i++) {
        const Fan& f = fans[i];
        float y = f.y + 0.18f + (sinf(globalT * sp + f.phase) * 0.5f + 0.5f) * amp;
        glColor3f(f.sr, f.sg, f.sb);
        box(f.x, y + 0.26f, f.z, 0.42f, 0.52f, 0.32f);
        glColor3f(f.hr, f.hg, f.hb);
        box(f.x, y + 0.64f, f.z, 0.22f, 0.24f, 0.22f);
        if (excite > 0.35f && f.phase > 3.0f) {   // arms up when the crowd goes wild
            box(f.x - 0.2f, y + 0.75f, f.z, 0.08f, 0.4f, 0.08f);
            box(f.x + 0.2f, y + 0.75f, f.z, 0.08f, 0.4f, 0.08f);
        }
    }
}

// Animated chevron pattern used by every LED board
void ribbonColor(float u, float& r, float& g, float& b) {
    float w = 0.5f + 0.5f * sinf(u * 0.9f - globalT * 3.0f);
    float st = fmodf(u * 1.2f - globalT * 4.0f, 1.0f);
    if (st < 0) st += 1;
    float br = st < 0.5f ? 1.0f : 0.55f;
    r = (1.0f * (1 - w) + 0.1f * w) * br;
    g = (0.45f * (1 - w) + 0.75f * w) * br;
    b = (0.1f * (1 - w) + 1.0f * w) * br;
    if (excite > 0.05f) {
        float e = excite * (0.6f + 0.4f * sinf(globalT * 30));
        r = lerpf(r, 1.0f, e); g = lerpf(g, 0.85f, e); b = lerpf(b, 0.2f, e);
    }
}
void ribbon(float x0, float z0, float x1, float z1, float y0, float y1, int segs) {
    float len = hdist(x0, z0, x1, z1);
    glBegin(GL_QUADS);
    for (int s = 0; s < segs; s++) {
        float t0 = s / (float)segs, t1 = (s + 1) / (float)segs, r, g, b;
        ribbonColor(t0 * len, r, g, b);
        glColor3f(r, g, b);
        glVertex3f(lerpf(x0, x1, t0), y0, lerpf(z0, z1, t0));
        glVertex3f(lerpf(x0, x1, t1), y0, lerpf(z0, z1, t1));
        glVertex3f(lerpf(x0, x1, t1), y1, lerpf(z0, z1, t1));
        glVertex3f(lerpf(x0, x1, t0), y1, lerpf(z0, z1, t0));
    }
    glEnd();
}
void drawRibbons() {
    glDisable(GL_LIGHTING);
    glColor3f(0.05f, 0.05f, 0.06f);
    boxMM(-9.6f, 0, -9.4f, 9.6f, 0.9f, -9.2f);
    boxMM(-9.6f, 0, 9.2f, 9.6f, 0.9f, 9.4f);
    boxMM(-9.75f, 0, -9.0f, -9.55f, 0.9f, 9.0f);
    boxMM(9.55f, 0, -9.0f, 9.75f, 0.9f, 9.0f);
    ribbon(-9.5f, -9.18f, 9.5f, -9.18f, 0.08f, 0.82f, 60);
    ribbon(9.5f, 9.18f, -9.5f, 9.18f, 0.08f, 0.82f, 60);
    ribbon(-9.53f, -8.9f, -9.53f, 8.9f, 0.08f, 0.82f, 56);
    ribbon(9.53f, 8.9f, 9.53f, -8.9f, 0.08f, 0.82f, 56);
    // high ring around the arena walls
    ribbon(-17.9f, -17.9f, 17.9f, -17.9f, 4.4f, 5.0f, 80);
    ribbon(17.9f, 17.9f, -17.9f, 17.9f, 4.4f, 5.0f, 80);
    ribbon(-17.9f, 17.9f, -17.9f, -17.9f, 4.4f, 5.0f, 80);
    ribbon(17.9f, -17.9f, 17.9f, 17.9f, 4.4f, 5.0f, 80);
    glEnable(GL_LIGHTING);
}

void drawJumbotron() {
    glDisable(GL_LIGHTING);
    glColor3f(0.07f, 0.07f, 0.09f);
    boxMM(-6.4f, 5.6f, -17.95f, 6.4f, 11.2f, -17.5f);
    glBegin(GL_QUADS);
    glColor3f(0.02f, 0.03f, 0.08f); glVertex3f(-6.1f, 5.9f, -17.48f); glVertex3f(6.1f, 5.9f, -17.48f);
    glColor3f(0.05f, 0.08f, 0.2f);  glVertex3f(6.1f, 10.9f, -17.48f); glVertex3f(-6.1f, 10.9f, -17.48f);
    glEnd();
    ribbon(-6.1f, -17.46f, 6.1f, -17.46f, 5.95f, 6.3f, 40);

    glPushMatrix();
    glTranslatef(0, 0, -17.45f);
    char buf[32];
    if (gstate == MENU) {
        glColor3f(1.0f, 0.55f, 0.15f);
        strokeCentered(0, 8.6f, 1.2f, "STREET HOOPS", 4);
        glColor3f(0.3f, 0.8f, 1.0f);
        strokeCentered(0, 7.0f, 0.9f, "1 v 1", 3);
    } else {
        glColor3f(1.0f, 0.55f, 0.15f); strokeCentered(-4.0f, 9.8f, 0.55f, "HOME", 3);
        glColor3f(0.35f, 0.6f, 1.0f);  strokeCentered(4.0f, 9.8f, 0.55f, "AWAY", 3);
        glColor3f(1, 1, 1);
        sprintf(buf, "%d", pl[0].score); strokeCentered(-4.0f, 7.0f, 2.0f, buf, 5);
        sprintf(buf, "%d", pl[1].score); strokeCentered(4.0f, 7.0f, 2.0f, buf, 5);
        int t = (int)ceilf(gameTime);
        sprintf(buf, "%d:%02d", t / 60, t % 60);
        glColor3f(1.0f, 0.9f, 0.3f); strokeCentered(0, 8.4f, 1.1f, buf, 4);
        if (overtime) { glColor3f(1, 0.3f, 0.3f); strokeCentered(0, 7.0f, 0.6f, "OT", 3); }
    }
    glPopMatrix();
    glEnable(GL_LIGHTING);
}

void drawHoop() {
    glEnable(GL_LIGHTING);
    // pole, padding, base, arm
    glColor3f(0.25f, 0.27f, 0.3f);
    glPushMatrix(); glTranslatef(0, 0, -7.9f); glRotatef(-90, 1, 0, 0); gluCylinder(quad, 0.12, 0.12, 3.55, 16, 1); glPopMatrix();
    glColor3f(0.15f, 0.3f, 0.75f);
    boxMM(-0.25f, 0, -8.15f, 0.25f, 2.0f, -7.65f);
    glColor3f(0.12f, 0.12f, 0.14f);
    boxMM(-0.7f, 0, -8.9f, 0.7f, 0.5f, -7.6f);
    glColor3f(0.3f, 0.32f, 0.36f);
    boxMM(-0.08f, 3.25f, -7.9f, 0.08f, 3.45f, -5.86f);
    // backboard frame and shooter's square
    glColor3f(0.95f, 0.95f, 0.95f);
    float b0 = BOARD_Z - 0.05f, b1 = BOARD_Z;
    boxMM(-BOARD_HW, BOARD_Y0, b0, BOARD_HW, BOARD_Y0 + 0.05f, b1);
    boxMM(-BOARD_HW, BOARD_Y1 - 0.05f, b0, BOARD_HW, BOARD_Y1, b1);
    boxMM(-BOARD_HW, BOARD_Y0, b0, -BOARD_HW + 0.05f, BOARD_Y1, b1);
    boxMM(BOARD_HW - 0.05f, BOARD_Y0, b0, BOARD_HW, BOARD_Y1, b1);
    glColor3f(0.95f, 0.3f, 0.1f);
    boxMM(-0.295f, 3.1f, b0 + 0.04f, -0.255f, 3.55f, b1 + 0.005f);
    boxMM(0.255f, 3.1f, b0 + 0.04f, 0.295f, 3.55f, b1 + 0.005f);
    boxMM(-0.295f, 3.51f, b0 + 0.04f, 0.295f, 3.55f, b1 + 0.005f);
    boxMM(-0.295f, 3.1f, b0 + 0.04f, 0.295f, 3.14f, b1 + 0.005f);
    // rim
    glColor3f(1.0f, 0.35f, 0.05f);
    boxMM(-0.06f, RIM_Y - 0.05f, BOARD_Z, 0.06f, RIM_Y, RIM_Z - RIM_R + 0.01f);
    specOn();
    glPushMatrix(); glTranslatef(RIM_X, RIM_Y, RIM_Z); glRotatef(90, 1, 0, 0); glutSolidTorus(RIM_TUBE, RIM_R, 10, 36); glPopMatrix();
    specOff();

    // net: 4 rings of points joined in a diamond mesh, swings after a make
    glDisable(GL_LIGHTING);
    glColor3f(0.95f, 0.95f, 0.95f);
    glLineWidth(1.6f);
    const int N = 14;
    float ys[4] = { 0, -0.15f, -0.30f, -0.44f }, rs[4] = { RIM_R, 0.2f, 0.17f, 0.14f };
    float pts[4][N][3];
    for (int k = 0; k < 4; k++) {
        float sway = sinf(globalT * 16) * netSwing * 0.05f * k;
        float squeeze = 1.0f - netSwing * 0.25f * (k / 3.0f);
        for (int i = 0; i < N; i++) {
            float a = 2 * PI * (i + 0.5f * (k % 2)) / N;
            pts[k][i][0] = RIM_X + sinf(a) * rs[k] * squeeze;
            pts[k][i][1] = RIM_Y + ys[k] - netSwing * 0.06f * k;
            pts[k][i][2] = RIM_Z + cosf(a) * rs[k] * squeeze + sway;
        }
    }
    glBegin(GL_LINES);
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < N; i++) {
            int j1 = (k % 2 == 0) ? (i - 1 + N) % N : (i + 1) % N;
            glVertex3fv(pts[k][i]); glVertex3fv(pts[k + 1][i]);
            glVertex3fv(pts[k][i]); glVertex3fv(pts[k + 1][j1]);
        }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawGlass() {
    glDisable(GL_LIGHTING);
    glDepthMask(GL_FALSE);
    glColor4f(0.75f, 0.85f, 1.0f, 0.18f);
    glBegin(GL_QUADS);
    glVertex3f(-BOARD_HW, BOARD_Y0, BOARD_Z); glVertex3f(BOARD_HW, BOARD_Y0, BOARD_Z);
    glVertex3f(BOARD_HW, BOARD_Y1, BOARD_Z); glVertex3f(-BOARD_HW, BOARD_Y1, BOARD_Z);
    glEnd();
    glDepthMask(GL_TRUE);
    glEnable(GL_LIGHTING);
}

// ----------------------------------------------------------------------------
//  Player model
// ----------------------------------------------------------------------------
void drawNumber(int num) {
    char buf[8];
    sprintf(buf, "%d", num);
    float sc = 0.0019f, w = strokeWidth(buf) * sc;
    glDisable(GL_LIGHTING);
    glColor3f(1, 1, 1);
    glLineWidth(3.0f);
    for (int side = 0; side < 2; side++) {
        glPushMatrix();
        if (side) glRotatef(180, 0, 1, 0);
        glTranslatef(-w * 0.5f, 1.2f, 0.137f);
        glScalef(sc, sc, sc);
        for (char* c = buf; *c; c++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *c);
        glPopMatrix();
    }
    glEnable(GL_LIGHTING);
}

void drawPlayer(const Player& p, bool hasBall, bool defending, float ballH) {
    glEnable(GL_LIGHTING);
    glPushMatrix();
    glTranslatef(p.x, p.y, p.z);
    glRotatef(p.facing * 180.0f / PI, 0, 1, 0);
    float sw = sinf(p.animT) * p.moveAmt;
    bool air = p.y > 0.05f;

    // Legs: cylinder + sock + shoe
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        glTranslatef(side * 0.12f, 0.95f, 0);
        float ang = air ? (side < 0 ? -30.0f : 15.0f) : sw * 38.0f * side;
        if (defending && !air) glRotatef(side * 8.0f, 0, 0, 1);
        glRotatef(ang, 1, 0, 0);
        glRotatef(90, 1, 0, 0);
        glColor3f(p.sr, p.sg, p.sb);
        gluCylinder(quad, 0.085, 0.07, 0.8, 12, 1);
        glColor3f(0.95f, 0.95f, 0.95f);
        glPushMatrix(); glTranslatef(0, 0, 0.62f); gluCylinder(quad, 0.075, 0.073, 0.2, 10, 1); glPopMatrix();
        glColor3f(0.12f, 0.12f, 0.14f);
        box(0, 0.05f, 0.86f, 0.14f, 0.3f, 0.11f);
        glColor3f(p.jr, p.jg, p.jb);
        box(0, 0.05f, 0.83f, 0.145f, 0.2f, 0.03f);
        glPopMatrix();
    }

    // Shorts, jersey, trim
    glColor3f(p.jr * 0.8f, p.jg * 0.8f, p.jb * 0.8f);
    box(0, 0.92f, 0, 0.46f, 0.34f, 0.28f);
    glColor3f(0.95f, 0.95f, 0.95f);
    box(-0.232f, 0.92f, 0, 0.02f, 0.34f, 0.1f);
    box(0.232f, 0.92f, 0, 0.02f, 0.34f, 0.1f);
    glColor3f(p.jr, p.jg, p.jb);
    box(0, 1.33f, 0, 0.46f, 0.56f, 0.27f);
    box(0, 1.56f, 0, 0.52f, 0.12f, 0.27f);
    glColor3f(0.95f, 0.95f, 0.95f);
    box(0, 1.08f, 0, 0.465f, 0.04f, 0.275f);
    drawNumber(p.number);

    // Neck and head (sphere + hair + eyes + headband)
    glColor3f(p.sr, p.sg, p.sb);
    glPushMatrix(); glTranslatef(0, 1.62f, 0); glRotatef(-90, 1, 0, 0); gluCylinder(quad, 0.065, 0.065, 0.12, 10, 1); glPopMatrix();
    glPushMatrix();
    glTranslatef(0, 1.81f, 0);
    glutSolidSphere(0.135, 18, 14);
    glColor3f(p.hr, p.hg, p.hb);
    glPushMatrix(); glTranslatef(0, 0.05f, -0.012f); glScalef(1.03f, 0.7f, 1.03f); glutSolidSphere(0.135, 16, 10); glPopMatrix();
    glColor3f(0.05f, 0.05f, 0.05f);
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix(); glTranslatef(side * 0.048f, 0.0f, 0.122f); glutSolidSphere(0.02, 8, 6); glPopMatrix();
    }
    glColor3f(p.jr, p.jg, p.jb);
    glPushMatrix(); glTranslatef(0, 0.06f, 0); glRotatef(90, 1, 0, 0); glutSolidTorus(0.02, 0.133, 6, 24); glPopMatrix();
    glPopMatrix();

    // Arms: pose depends on what the player is doing
    for (int side = -1; side <= 1; side += 2) {
        bool right = side < 0;
        float pitch, roll;
        if (p.shootPose > 0.05f || p.charging || p.dunking || (air && !hasBall)) { pitch = -168.0f; roll = -side * 8.0f; }
        else if (p.reachT > 0 && right)  { pitch = -85.0f; roll = side * 5.0f; }
        else if (hasBall && right)       { pitch = -20.0f - ballH * 35.0f; roll = side * 14.0f; }
        else if (hasBall)                { pitch = -45.0f; roll = side * 28.0f; }
        else if (defending)              { pitch = -30.0f + sinf(p.animT * 1.5f) * 6.0f; roll = side * 60.0f; }
        else                             { pitch = -sw * 35.0f * side; roll = side * 8.0f; }
        glPushMatrix();
        glTranslatef(side * 0.3f, 1.57f, 0);
        glRotatef(roll, 0, 0, 1);
        glRotatef(pitch, 1, 0, 0);
        glRotatef(90, 1, 0, 0);
        glColor3f(p.sr, p.sg, p.sb);
        gluCylinder(quad, 0.062, 0.05, 0.62, 10, 1);
        glColor3f(0.95f, 0.95f, 0.95f);
        glPushMatrix(); glTranslatef(0, 0, 0.5f); gluCylinder(quad, 0.056, 0.054, 0.07, 10, 1); glPopMatrix();
        glColor3f(p.sr, p.sg, p.sb);
        glTranslatef(0, 0, 0.66f);
        glutSolidSphere(0.058, 10, 8);
        glPopMatrix();
    }
    glPopMatrix();
}

void drawBall() {
    glEnable(GL_LIGHTING);
    glPushMatrix();
    glTranslatef(ball.x, ball.y, ball.z);
    glRotatef(ball.spin, 1, 0, 0.3f);
    specOn();
    glColor3f(0.95f, 0.45f, 0.12f);
    glutSolidSphere(BALL_R, 24, 18);
    glColor3f(0.08f, 0.05f, 0.03f);
    glutSolidTorus(0.006, BALL_R, 6, 32);
    glPushMatrix(); glRotatef(90, 0, 1, 0); glutSolidTorus(0.006, BALL_R, 6, 32); glPopMatrix();
    glPushMatrix(); glRotatef(90, 1, 0, 0); glutSolidTorus(0.006, BALL_R, 6, 32); glPopMatrix();
    specOff();
    glPopMatrix();
}

void blob(float x, float z, float r, float a) {
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(0, 0, 0, a);
    glVertex3f(x, 0.03f, z);
    glColor4f(0, 0, 0, 0);
    for (int i = 0; i <= 20; i++) { float t = i * 2 * PI / 20; glVertex3f(x + cosf(t) * r, 0.03f, z + sinf(t) * r); }
    glEnd();
}
void floorRing(float x, float z, float r0, float r1, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 32; i++) {
        float t = i * 2 * PI / 32;
        glVertex3f(x + cosf(t) * r0, 0.035f, z + sinf(t) * r0);
        glVertex3f(x + cosf(t) * r1, 0.035f, z + sinf(t) * r1);
    }
    glEnd();
}
void drawFloorFX() {
    glDisable(GL_LIGHTING);
    glDepthMask(GL_FALSE);
    for (int i = 0; i < 2; i++) blob(pl[i].x, pl[i].z, 0.55f - pl[i].y * 0.15f, 0.5f - pl[i].y * 0.2f);
    blob(ball.x, ball.z, 0.15f + ball.y * 0.03f, clampf(0.5f - ball.y * 0.07f, 0.08f, 0.5f));
    float pulse = 0.55f + 0.2f * sinf(globalT * 6);
    floorRing(pl[0].x, pl[0].z, 0.52f, 0.6f, 1.0f, 0.55f, 0.15f, pulse);
    floorRing(pl[1].x, pl[1].z, 0.52f, 0.6f, 0.3f, 0.55f, 1.0f, pulse);
    glDepthMask(GL_TRUE);
    glEnable(GL_LIGHTING);
}

void drawTrail() {
    if (ball.trailN <= 0) return;
    glDisable(GL_LIGHTING);
    glPointSize(7);
    glBegin(GL_POINTS);
    for (int i = 0; i < ball.trailN; i++) {
        float a = (1.0f - i / (float)ball.trailN) * 0.45f;
        glColor4f(1.0f, 0.75f, 0.3f, a);
        glVertex3fv(ball.trail[i]);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawMarker() {
    const Player& p = pl[0];
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 0.75f, 0.15f);
    glPushMatrix();
    glTranslatef(p.x, p.y + 2.4f + sinf(globalT * 4) * 0.06f, p.z);
    glRotatef(90, 1, 0, 0);
    glutSolidCone(0.11, 0.22, 12, 1);
    glPopMatrix();
    glEnable(GL_LIGHTING);
}

// ----------------------------------------------------------------------------
//  Particles (confetti)
// ----------------------------------------------------------------------------
void burst(float x, float y, float z, int n, int team) {
    for (int i = 0; i < n; i++) {
        Particle q;
        q.x = x; q.y = y; q.z = z;
        q.vx = frange(-3, 3); q.vy = frange(2, 7); q.vz = frange(-2.5f, 3.5f);
        q.life = q.maxLife = frange(1.2f, 2.4f);
        int c = rand() % 3;
        if (c == 0) { q.r = 1.0f; q.g = 0.85f; q.b = 0.2f; }
        else if (c == 1) { q.r = 1; q.g = 1; q.b = 1; }
        else if (team == 0) { q.r = 1.0f; q.g = 0.45f; q.b = 0.1f; }
        else { q.r = 0.25f; q.g = 0.5f; q.b = 1.0f; }
        parts.push_back(q);
    }
}
void updateParticles(float dt) {
    for (size_t i = 0; i < parts.size();) {
        Particle& q = parts[i];
        q.vy -= 6.0f * dt;
        float drag = 1.0f - dt * 0.8f;
        q.vx *= drag; q.vz *= drag;
        q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt;
        if (q.y < 0.04f) { q.y = 0.04f; q.vy *= -0.3f; q.vx *= 0.5f; q.vz *= 0.5f; }
        q.life -= dt;
        if (q.life <= 0) { parts[i] = parts.back(); parts.pop_back(); }
        else i++;
    }
}
void drawParticles() {
    if (parts.empty()) return;
    glDisable(GL_LIGHTING);
    glPointSize(6);
    glBegin(GL_POINTS);
    for (size_t i = 0; i < parts.size(); i++) {
        const Particle& q = parts[i];
        glColor4f(q.r, q.g, q.b, clampf(q.life / q.maxLife * 1.5f, 0, 1));
        glVertex3f(q.x, q.y, q.z);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

// ----------------------------------------------------------------------------
//  Game rules
// ----------------------------------------------------------------------------
void initPlayers() {
    for (int i = 0; i < 2; i++) pl[i] = Player();
    Player& h = pl[0];
    h.jr = 0.95f; h.jg = 0.38f; h.jb = 0.1f;
    h.sr = 0.55f; h.sg = 0.38f; h.sb = 0.27f;
    h.hr = 0.06f; h.hg = 0.05f; h.hb = 0.05f;
    h.number = 7;
    Player& a = pl[1];
    a.jr = 0.15f; a.jg = 0.35f; a.jb = 0.85f;
    a.sr = 0.85f; a.sg = 0.66f; a.sb = 0.5f;
    a.hr = 0.35f; a.hg = 0.2f; a.hb = 0.1f;
    a.number = 23;
}

void giveCheck(int i) {
    Player& a = pl[i];
    Player& d = pl[1 - i];
    a.x = 0; a.z = 2.6f; a.y = 0; a.vx = a.vy = a.vz = 0; a.facing = PI;
    d.x = 0; d.z = 0.9f; d.y = 0; d.vx = d.vy = d.vz = 0; d.facing = 0;
    a.charging = d.charging = a.dunking = d.dunking = false;
    ball.st = HELD; ball.owner = i; ball.shotLive = false; ball.trailN = 0;
    possTeam = i; needsClear = false;
    shotClock = SHOT_CLOCK;
    freezeT = 0.8f;
    aiDecT = 0;
    setSub(i == 0 ? "Check ball - YOUR BALL" : "Check ball - CPU BALL");
}

void grab(int i, bool steal) {
    Player& o = pl[1 - i];
    bool wasShot = ball.shotLive;
    ball.st = HELD; ball.owner = i; ball.shotLive = false; ball.dribPh = 0;
    o.charging = false; pl[i].charging = false;
    if (i != possTeam) {
        possTeam = i;
        needsClear = true;
        if (!steal) {
            if (wasShot) setSub(i == 0 ? "Defensive rebound - take it back!" : "CPU rebound");
            else setSub(i == 0 ? "Loose ball - yours! Take it back" : "CPU recovers the loose ball");
        }
    } else if (wasShot) {
        setSub(i == 0 ? "Offensive rebound!" : "CPU offensive rebound");
    }
    shotClock = SHOT_CLOCK;
    aiDecT = 0;
}

void doSteal(int i) {
    pl[i].steals++;
    grab(i, true);
    if (i == 0) showMsg("STEAL!", 0.3f, 1.0f, 0.5f, "Clear it beyond the arc");
    else showMsg("STRIPPED!", 1.0f, 0.3f, 0.25f, "The CPU took your ball");
    shakeT = 0.2f;
}

float contestFactor(int i, float range) {
    const Player& p = pl[i];
    const Player& o = pl[1 - i];
    float od = hdist(p.x, p.z, o.x, o.z);
    if (od >= range) return 0;
    float dR = maxf(hdist(p.x, p.z, RIM_X, RIM_Z), 0.01f);
    float fx = (RIM_X - p.x) / dR, fz = (RIM_Z - p.z) / dR;
    float dot = ((o.x - p.x) * fx + (o.z - p.z) * fz) / (od + 0.001f);
    if (dot < 0.1f) return 0;
    float c = (range - od) / range * 0.6f;
    if (!o.grounded() && od < 1.2f) c += 0.2f;
    return c;
}

// Launch the ball so that, with no error, it drops through the rim centre after T seconds.
void launchBall(int i, float sx, float sy, float sz, float tx, float tz, float T) {
    ball.x = sx; ball.y = sy; ball.z = sz;
    ball.vx = (tx - sx) / T;
    ball.vz = (tz - sz) / T;
    ball.vy = (RIM_Y - sy + 0.5f * GRAV * T * T) / T;
    ball.st = FLIGHT; ball.owner = -1; ball.shooter = i; ball.shotLive = true;
    ball.shotCounts = !needsClear; ball.touchedRim = false; ball.flightT = 0;
    ball.blockRolled[0] = ball.blockRolled[1] = false; ball.trailN = 0;
    ball.layup = ball.dunk = false; ball.shotPerfect = false; ball.shotThree = false;
    pl[i].fga++; pl[i].grabCD = 0.45f; pl[i].shootPose = 1.0f;
}

void shoot(int i, float charge) {
    Player& p = pl[i];
    p.charging = false;
    float dRim = hdist(p.x, p.z, RIM_X, RIM_Z);
    float timingErr = maxf(0.0f, fabsf(charge - IDEAL) - PERFECT_W);
    float contest = contestFactor(i, 1.5f);
    float err = timingErr * 1.6f + dRim * 0.018f + contest * 0.35f;
    bool perfect = (timingErr <= 0 && contest < 0.4f);
    if (perfect) err *= 0.12f;
    float ang = frand() * 2 * PI, mag = err * frange(0.35f, 1.0f);
    float tx = RIM_X + sinf(ang) * mag, tz = RIM_Z + cosf(ang) * mag * 1.3f;
    bool three = isThree(p.x, p.z);
    float fx = sinf(p.facing), fz = cosf(p.facing);
    if (p.grounded()) p.vy = 3.4f;
    launchBall(i, p.x + fx * 0.2f, p.y + 2.35f, p.z + fz * 0.2f, tx, tz, 0.75f + dRim * 0.065f);
    ball.shotThree = three;
    ball.shotPerfect = perfect;
    if (i == 0) {
        if (perfect) setSub("PERFECT RELEASE!");
        else if (contest >= 0.4f && timingErr <= 0.05f) setSub("Contested shot");
        else setSub(charge < IDEAL ? "Early release" : "Late release");
    }
}

void doLayup(int i) {
    Player& p = pl[i];
    float d = maxf(hdist(p.x, p.z, RIM_X, RIM_Z), 0.01f);
    float fx = (RIM_X - p.x) / d, fz = (RIM_Z - p.z) / d;
    float err = 0.05f + contestFactor(i, 1.4f) * 0.6f;
    float ang = frand() * 2 * PI, mag = err * frange(0.3f, 1.0f);
    p.vy = 4.6f; p.vx = fx * 1.5f; p.vz = fz * 1.5f;
    launchBall(i, p.x + fx * 0.3f, p.y + 2.5f, p.z + fz * 0.3f, RIM_X + sinf(ang) * mag, RIM_Z + cosf(ang) * mag, 0.7f);
    ball.layup = true;
}

void startDunk(int i) {
    Player& p = pl[i];
    float d = maxf(hdist(p.x, p.z, RIM_X, RIM_Z), 0.01f);
    float fx = (RIM_X - p.x) / d, fz = (RIM_Z - p.z) / d;
    float travel = maxf(d - 0.4f, 0.0f);
    p.dunking = true;
    p.vy = 6.0f;
    p.vx = fx * travel / 0.48f;
    p.vz = fz * travel / 0.48f;
    p.shootPose = 1.0f;
}

void releaseDunk(int i) {
    Player& p = pl[i];
    Player& o = pl[1 - i];
    p.fga++; p.grabCD = 0.6f;
    ball.st = FLIGHT; ball.owner = -1; ball.shooter = i; ball.shotLive = true; ball.shotCounts = !needsClear;
    ball.touchedRim = true; ball.shotPerfect = false; ball.shotThree = false; ball.layup = true; ball.dunk = true;
    ball.flightT = 0; ball.blockRolled[0] = ball.blockRolled[1] = true; ball.trailN = 0;
    if (!o.grounded() && hdist(p.x, p.z, o.x, o.z) < 1.2f && frand() < 0.4f) {
        ball.st = LOOSE; ball.shotLive = false;
        ball.vx = frange(-3, 3); ball.vy = 2.5f; ball.vz = frange(1.0f, 4.0f);
        o.blocks++;
        showMsg("REJECTED!", 1.0f, 0.9f, 0.3f, i == 0 ? "The CPU stuffed your dunk" : "You stuffed the dunk!");
        shakeT = 0.35f;
        return;
    }
    ball.x = RIM_X + (p.x - RIM_X) * 0.15f;
    ball.z = RIM_Z + (p.z - RIM_Z) * 0.15f;
    ball.y = RIM_Y + 0.3f;
    ball.vx = 0; ball.vy = -5.0f; ball.vz = 0;
    shakeT = 0.3f;
}

void doFinish(int i) {   // close to the rim: dunk if running in, otherwise layup
    Player& p = pl[i];
    float d = hdist(p.x, p.z, RIM_X, RIM_Z);
    bool dunk = d < 1.6f && p.moveAmt > 0.45f;
    if (i == 1 && frand() < 0.45f) dunk = false;
    if (dunk) startDunk(i); else doLayup(i);
}

void onScore() {
    int s = ball.shooter;
    Player& p = pl[s];
    ball.shotLive = false;
    netSwing = 1.0f;
    ball.vx *= 0.2f; ball.vz *= 0.2f; ball.vy *= 0.5f;
    scoreDelay = 1.4f;
    pendingCheck = 1 - s;
    if (!ball.shotCounts) {
        showMsg("NO BASKET", 1.0f, 0.7f, 0.2f, "Clear the ball beyond the arc after a rebound or steal");
        return;
    }
    int pts = ball.shotThree ? 3 : 2;
    bool swish = ball.shotPerfect && !ball.touchedRim;
    p.score += pts + (swish ? 1 : 0);
    p.fgm++;
    if (ball.shotThree) p.tpm++;
    const char* title = ball.dunk ? "SLAM DUNK!" : ball.layup ? "LAYUP!" : ball.shotThree ? "THREE!" : "BUCKET!";
    if (buzzer) title = "BUZZER BEATER!";
    char sub[96];
    sprintf(sub, "%s +%d%s", s == 0 ? "YOU" : "CPU", pts, swish ? "    SWISH BONUS +1" : "");
    if (s == 0) showMsg(title, 1.0f, 0.6f, 0.15f, sub);
    else showMsg(title, 0.4f, 0.65f, 1.0f, sub);
    excite = 1.0f; flashT = 0.5f;
    shakeT = ball.dunk ? 0.45f : 0.25f;
    burst(RIM_X, RIM_Y, RIM_Z, 110, s);
}

void shotClockViolation() {
    int h = ball.owner;
    if (pl[h].score > 0) pl[h].score--;
    showMsg("SHOT CLOCK!", 1.0f, 0.3f, 0.25f, h == 0 ? "Turnover, YOU lose 1 point" : "Turnover, CPU loses 1 point");
    giveCheck(1 - h);
}

void tryHumanSteal() {
    Player& h = pl[0];
    Player& a = pl[1];
    if (h.stealCD > 0) return;
    h.stealCD = 0.7f;
    h.reachT = 0.3f;
    if (ball.st == HELD && ball.owner == 1 && !a.dunking && hdist(h.x, h.z, a.x, a.z) < 1.3f) {
        float chance = (a.charging ? 0.4f : 0.25f) - difficulty * 0.04f;
        if (frand() < chance) doSteal(0);
        else { h.stealCD = 1.2f; h.stumbleT = 0.45f; setSub("Reach-in missed - off balance!"); }
    }
}

// ----------------------------------------------------------------------------
//  Movement
// ----------------------------------------------------------------------------
void movePlayer(Player& p, float tvx, float tvz, float dt) {
    if (p.stumbleT > 0) { tvx *= 0.45f; tvz *= 0.45f; }
    float k = clampf(dt * 10.0f, 0, 1);
    if (!p.grounded()) k *= 0.3f;
    if (p.dunking) k = 0;
    p.vx += (tvx - p.vx) * k;
    p.vz += (tvz - p.vz) * k;
    p.x += p.vx * dt;
    p.z += p.vz * dt;
    p.vy -= GRAV * 1.25f * dt;
    p.y += p.vy * dt;
    if (p.y < 0) { p.y = 0; p.vy = 0; }
    p.x = clampf(p.x, -COURT_HW + 0.3f, COURT_HW - 0.3f);
    p.z = clampf(p.z, BASE_Z + 0.3f, MID_Z - 0.3f);
    float sp = sqrtf(p.vx * p.vx + p.vz * p.vz);
    p.moveAmt = clampf(sp / 4.5f, 0, 1);
    p.animT += dt * (4.0f + sp * 2.2f);
}

void turnTo(Player& p, float target, float dt) {
    float d = target - p.facing;
    while (d > PI) d -= 2 * PI;
    while (d < -PI) d += 2 * PI;
    p.facing += d * clampf(dt * 12.0f, 0, 1);
}

void updateHuman(float dt) {
    Player& p = pl[0];
    Player& o = pl[1];
    bool hasBall = (ball.st == HELD && ball.owner == 0);
    bool canAct = (freezeT <= 0 && !buzzer);
    float ix = 0, iz = 0;
    if (canAct && !p.dunking) {
        if (keyDown['a'] || specDown[GLUT_KEY_LEFT]) ix -= 1;
        if (keyDown['d'] || specDown[GLUT_KEY_RIGHT]) ix += 1;
        if (keyDown['w'] || specDown[GLUT_KEY_UP]) iz -= 1;
        if (keyDown['s'] || specDown[GLUT_KEY_DOWN]) iz += 1;
    }
    float l = sqrtf(ix * ix + iz * iz);
    if (l > 0) { ix /= l; iz /= l; }
    float spd = hasBall ? 4.6f : 5.0f;
    if (p.charging) spd = 0;
    movePlayer(p, ix * spd, iz * spd, dt);

    if (p.charging || p.dunking || (hasBall && l == 0)) turnTo(p, angleTo(p.x, p.z, RIM_X, RIM_Z), dt);
    else if (l > 0) turnTo(p, atan2f(ix, iz), dt);
    else if (ball.st == HELD) turnTo(p, angleTo(p.x, p.z, o.x, o.z), dt);
    else turnTo(p, angleTo(p.x, p.z, ball.x, ball.z), dt);

    if (!canAct) { p.charging = false; return; }
    if (spacePressed) {
        if (hasBall && p.grounded() && !p.charging && !p.dunking) {
            if (hdist(p.x, p.z, RIM_X, RIM_Z) < 1.8f) doFinish(0);
            else { p.charging = true; p.charge = 0; }
        } else if (!hasBall && p.grounded()) {
            p.vy = 4.6f;   // jump to block or rebound
        }
    }
    if (p.charging) {
        p.charge = minf(p.charge + dt / CHARGE_TIME, 1.0f);
        if (!spaceHeld) shoot(0, p.charge);
    }
    if (stealPressed) tryHumanSteal();
}

void aiMoveToward(const Player& a, float tx, float tz, float spd, float& vx, float& vz) {
    float dx = tx - a.x, dz = tz - a.z, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.08f) { vx = vz = 0; return; }
    float s = spd * clampf(d / 0.6f, 0, 1);
    vx = dx / d * s;
    vz = dz / d * s;
}

void aiPickTarget() {
    float u = frand(), r;
    float pDrive = 0.25f + 0.1f * difficulty;
    if (u < pDrive) r = 1.0f;
    else if (u < pDrive + 0.4f) r = frange(3.5f, 5.5f);
    else r = 7.4f;
    float ang = frange(-1.3f, 1.3f);
    aiTX = clampf(RIM_X + sinf(ang) * r, -7.0f, 7.0f);
    aiTZ = clampf(RIM_Z + cosf(ang) * r, -6.6f, 6.6f);
    aiDecT = frange(2.0f, 3.5f);
}

void aiStartShot() {
    Player& a = pl[1];
    a.charging = true;
    a.charge = 0;
    float n = (frand() + frand() + frand() - 1.5f) * 2.0f * DIFFS[difficulty].noise;
    aiTargetCharge = clampf(IDEAL + n, 0.4f, 1.0f);
}

void updateAI(float dt) {
    Player& a = pl[1];
    Player& h = pl[0];
    const Difficulty& D = DIFFS[difficulty];
    bool canAct = (freezeT <= 0 && !buzzer);
    float vx = 0, vz = 0;
    float face = angleTo(a.x, a.z, h.x, h.z);
    bool aiBall = (ball.st == HELD && ball.owner == 1);
    bool humanBall = (ball.st == HELD && ball.owner == 0);

    if (canAct && !a.dunking) {
        if (aiBall) {
            // ---------------- offense ----------------
            face = angleTo(a.x, a.z, RIM_X, RIM_Z);
            float dRim = hdist(a.x, a.z, RIM_X, RIM_Z);
            if (a.charging) {
                a.charge += dt / CHARGE_TIME;
                if (a.charge >= aiTargetCharge) shoot(1, a.charge);
            } else if (needsClear) {
                float dx = a.x - RIM_X, dz = a.z - RIM_Z, l = sqrtf(dx * dx + dz * dz);
                if (l < 0.1f) { dx = 0; dz = 1; l = 1; }
                aiMoveToward(a, clampf(RIM_X + dx / l * 7.9f, -7.0f, 7.0f), clampf(RIM_Z + dz / l * 7.9f, -6.5f, 6.5f),
                             D.speed * 0.92f, vx, vz);
                if (vx * vx + vz * vz > 0.1f) face = atan2f(vx, vz);
            } else {
                aiDecT -= dt;
                if (aiDecT <= 0) aiPickTarget();
                float od = hdist(a.x, a.z, h.x, h.z);
                bool open = od > 1.6f;
                bool reached = hdist(a.x, a.z, aiTX, aiTZ) < 0.5f;
                if (dRim < 1.7f && a.grounded()) {
                    doFinish(1);
                } else if (a.grounded() && ((reached && (open || frand() < dt * 1.5f)) ||
                                            (open && dRim < 7.8f && frand() < dt * 0.8f) || shotClock < 2.0f)) {
                    aiStartShot();
                } else {
                    aiMoveToward(a, aiTX, aiTZ, D.speed * 0.92f, vx, vz);
                    // sidestep a defender standing in the way
                    float ml = sqrtf(vx * vx + vz * vz);
                    if (od < 1.4f && ml > 0.1f) {
                        float dxh = (h.x - a.x) / od, dzh = (h.z - a.z) / od;
                        if ((vx * dxh + vz * dzh) / ml > 0.5f) {
                            float px = -vz / ml, pz = vx / ml;
                            float sgn = (px * dxh + pz * dzh) > 0 ? -1.0f : 1.0f;
                            vx = vx * 0.5f + px * sgn * D.speed * 0.8f;
                            vz = vz * 0.5f + pz * sgn * D.speed * 0.8f;
                        }
                    }
                    if (vx * vx + vz * vz > 0.5f && dRim > 2.5f) face = atan2f(vx, vz);
                }
            }
        } else if (humanBall) {
            // ---------------- defense ----------------
            float dx = RIM_X - h.x, dz = RIM_Z - h.z, l = maxf(sqrtf(dx * dx + dz * dz), 0.1f);
            float gap = h.charging ? 0.9f : 1.1f;
            float lag = clampf(dt * D.react, 0, 1);
            aiGuardX = lerpf(aiGuardX, h.x + dx / l * gap, lag);
            aiGuardZ = lerpf(aiGuardZ, h.z + dz / l * gap, lag);
            aiMoveToward(a, aiGuardX, aiGuardZ, D.speed, vx, vz);
            float hd = hdist(a.x, a.z, h.x, h.z);
            if (h.charging || h.dunking) {
                if (!aiContestRolled) {
                    aiContestRolled = true;
                    aiWillContest = frand() < D.contest;
                    aiJumpAt = frange(0.45f, 0.8f);
                }
                bool timing = h.dunking || h.charge > aiJumpAt;
                if (aiWillContest && timing && a.grounded() && hd < 2.0f) { a.vy = 4.5f; aiWillContest = false; }
            } else {
                aiContestRolled = false;
                if (hd < 1.0f && a.stealCD <= 0 && frand() < dt * 1.1f) {
                    a.stealCD = 1.4f;
                    a.reachT = 0.3f;
                    if (frand() < D.steal) doSteal(1);
                    else a.stumbleT = 0.35f;
                }
            }
        } else {
            // ---------------- loose ball / shot in the air ----------------
            float tx = ball.x, tz = ball.z;
            if (ball.shotLive && ball.y > 1.5f) {
                float dx = ball.x - RIM_X, dz = ball.z - RIM_Z, l = sqrtf(dx * dx + dz * dz);
                if (l < 0.1f) { dx = 0; dz = 1; l = 1; }
                tx = RIM_X + dx / l * 1.4f;
                tz = RIM_Z + dz / l * 1.4f;
            }
            if (scoreDelay > 0) { tx = a.x; tz = a.z; }
            aiMoveToward(a, tx, tz, D.speed, vx, vz);
            face = angleTo(a.x, a.z, ball.x, ball.z);
            if (ball.st == LOOSE && hdist(a.x, a.z, ball.x, ball.z) < 1.1f && ball.y > 2.2f && ball.y < 3.6f &&
                a.grounded() && frand() < dt * 5.0f)
                a.vy = 4.5f;
        }
    }
    if (!humanBall) { aiGuardX = a.x; aiGuardZ = a.z; }
    if (a.charging) vx = vz = 0;
    movePlayer(a, vx, vz, dt);
    turnTo(a, face, dt);
}

// ----------------------------------------------------------------------------
//  Ball physics
// ----------------------------------------------------------------------------
void collideRim() {
    float hx = ball.x - RIM_X, hz = ball.z - RIM_Z, hl = sqrtf(hx * hx + hz * hz);
    if (hl < 1e-4f) { hx = 1; hz = 0; hl = 1; }
    float qx = RIM_X + hx / hl * RIM_R, qz = RIM_Z + hz / hl * RIM_R, qy = RIM_Y;
    float dx = ball.x - qx, dy = ball.y - qy, dz = ball.z - qz, d = sqrtf(dx * dx + dy * dy + dz * dz);
    float minD = BALL_R + RIM_TUBE;
    if (d < minD && d > 1e-5f) {
        float nx = dx / d, ny = dy / d, nz = dz / d;
        ball.x = qx + nx * minD; ball.y = qy + ny * minD; ball.z = qz + nz * minD;
        float vn = ball.vx * nx + ball.vy * ny + ball.vz * nz;
        if (vn < 0) {
            ball.vx -= 1.6f * vn * nx; ball.vy -= 1.6f * vn * ny; ball.vz -= 1.6f * vn * nz;
            ball.vx = ball.vx * 0.9f + frange(-0.2f, 0.2f);
            ball.vz = ball.vz * 0.9f + frange(-0.2f, 0.2f);
            ball.vy *= 0.9f;
            netSwing = maxf(netSwing, 0.3f);
        }
        ball.touchedRim = true;
        if (ball.st == FLIGHT) ball.st = LOOSE;
    }
}

void collideBoard(float pz) {
    if (ball.x > -BOARD_HW - BALL_R && ball.x < BOARD_HW + BALL_R && ball.y > BOARD_Y0 - BALL_R && ball.y < BOARD_Y1 + BALL_R) {
        float front = BOARD_Z + BALL_R, back = BOARD_Z - 0.05f - BALL_R;
        bool hit = false;
        if (pz >= front && ball.z < front) { ball.z = front; if (ball.vz < 0) ball.vz = -ball.vz * 0.6f; hit = true; }
        else if (pz <= back && ball.z > back) { ball.z = back; if (ball.vz > 0) ball.vz = -ball.vz * 0.6f; hit = true; }
        if (hit) { ball.touchedRim = true; if (ball.st == FLIGHT) ball.st = LOOSE; }
    }
}

void updateBall(float dt) {
    if (ball.st == HELD) {
        const Player& p = pl[ball.owner];
        float fx = sinf(p.facing), fz = cosf(p.facing), rx = -cosf(p.facing), rz = sinf(p.facing);
        if (p.dunking) {
            ball.x = p.x + fx * 0.3f; ball.y = p.y + 2.5f; ball.z = p.z + fz * 0.3f;
        } else if (p.charging) {
            ball.x = p.x + fx * 0.18f; ball.y = p.y + 2.2f + p.charge * 0.15f; ball.z = p.z + fz * 0.18f;
        } else {
            ball.dribPh += dt * (6.0f + p.moveAmt * 5.0f);
            float h = fabsf(sinf(ball.dribPh));
            ball.x = p.x + rx * 0.36f + fx * 0.28f;
            ball.z = p.z + rz * 0.36f + fz * 0.28f;
            ball.y = p.y + BALL_R + h * 0.85f;
        }
        ball.spin += dt * 200.0f * p.moveAmt;
        if (ball.trailN > 0) ball.trailN--;
        return;
    }

    if (ball.st == FLIGHT) {
        for (int i = 15; i > 0; i--) { ball.trail[i][0] = ball.trail[i - 1][0]; ball.trail[i][1] = ball.trail[i - 1][1]; ball.trail[i][2] = ball.trail[i - 1][2]; }
        ball.trail[0][0] = ball.x; ball.trail[0][1] = ball.y; ball.trail[0][2] = ball.z;
        if (ball.trailN < 16) ball.trailN++;
    } else if (ball.trailN > 0) ball.trailN--;
    ball.spin += dt * 500.0f;

    const int STEPS = 5;
    float h = dt / STEPS;
    for (int s = 0; s < STEPS; s++) {
        float py = ball.y, pz = ball.z;
        ball.vy -= GRAV * h;
        ball.x += ball.vx * h; ball.y += ball.vy * h; ball.z += ball.vz * h;
        ball.flightT += h;
        collideRim();
        collideBoard(pz);
        if (ball.shotLive && py >= RIM_Y && ball.y < RIM_Y && ball.vy < 0 &&
            hdist(ball.x, ball.z, RIM_X, RIM_Z) < RIM_R - BALL_R * 0.3f)
            onScore();
        if (ball.y < BALL_R) {
            ball.y = BALL_R;
            if (ball.shotLive && !ball.touchedRim && ball.st == FLIGHT) setSub("AIR BALL!");
            if (ball.vy < 0) ball.vy = -ball.vy * 0.68f;
            if (ball.vy < 0.7f) ball.vy = 0;
            ball.vx *= 0.88f; ball.vz *= 0.88f;
            ball.st = LOOSE; ball.shotLive = false;
        }
        if (ball.x < -7.6f) { ball.x = -7.6f; ball.vx = fabsf(ball.vx) * 0.6f; }
        if (ball.x > 7.6f)  { ball.x = 7.6f;  ball.vx = -fabsf(ball.vx) * 0.6f; }
        if (ball.z < -7.3f) { ball.z = -7.3f; ball.vz = fabsf(ball.vz) * 0.6f; }
        if (ball.z > 7.3f)  { ball.z = 7.3f;  ball.vz = -fabsf(ball.vz) * 0.6f; }
    }
    if (ball.y <= BALL_R + 0.001f && ball.vy == 0) {   // rolling friction
        float f = 1.0f - dt * 1.2f;
        ball.vx *= f; ball.vz *= f;
    }

    // Blocks: a jumping defender's hands meet the ball early in its flight
    if (ball.st == FLIGHT && ball.flightT < 0.45f) {
        for (int i = 0; i < 2; i++) {
            if (i == ball.shooter || ball.blockRolled[i]) continue;
            Player& p = pl[i];
            if (p.y < 0.2f) continue;
            float hx = p.x + sinf(p.facing) * 0.15f, hy = p.y + 2.4f, hz = p.z + cosf(p.facing) * 0.15f;
            float dx = ball.x - hx, dy = ball.y - hy, dz = ball.z - hz;
            if (dx * dx + dy * dy + dz * dz < 0.5f * 0.5f) {
                ball.blockRolled[i] = true;
                float chance = (i == 1) ? 0.22f + 0.1f * difficulty : 0.5f;
                if (frand() < chance) {
                    ball.st = LOOSE; ball.shotLive = false;
                    ball.vx = -ball.vx * 0.35f + frange(-2, 2);
                    ball.vz = -ball.vz * 0.35f + frange(-1, 2);
                    ball.vy = 2.0f;
                    p.blocks++;
                    if (i == 0) showMsg("BLOCKED!", 0.3f, 1.0f, 0.5f, "Get the rebound!");
                    else showMsg("SWATTED!", 1.0f, 0.3f, 0.25f, "The CPU blocked your shot");
                    shakeT = 0.3f; excite = maxf(excite, 0.6f);
                }
            }
        }
    }

    // Pick up a loose ball
    if (ball.st == LOOSE && scoreDelay <= 0 && !buzzer) {
        int best = -1;
        float bd = 1e9f;
        for (int i = 0; i < 2; i++) {
            const Player& p = pl[i];
            if (p.grabCD > 0 || p.dunking) continue;
            float d = hdist(p.x, p.z, ball.x, ball.z);
            if (d < 0.75f && ball.y < 2.5f + p.y) {
                if (ball.shotLive && hdist(ball.x, ball.z, RIM_X, RIM_Z) < 0.5f && ball.y > RIM_Y - 0.25f) continue;
                if (d < bd) { bd = d; best = i; }
            }
        }
        if (best >= 0) grab(best, false);
    }
}

// ----------------------------------------------------------------------------
//  State changes
// ----------------------------------------------------------------------------
void setupMenuScene() {
    initPlayers();
    pl[0].x = -1.1f; pl[0].z = 1.4f; pl[0].facing = 0.6f;
    pl[1].x = 1.1f;  pl[1].z = 0.4f; pl[1].facing = -2.0f;
    ball.st = HELD; ball.owner = 0; ball.trailN = 0; ball.shotLive = false;
    gameTime = GAME_LEN;
    overtime = false;
    parts.clear();
    menuT = 0;
}

void startGame() {
    initPlayers();
    gameTime = GAME_LEN; buzzer = false; overtime = false;
    scoreDelay = 0; pendingCheck = -1; excite = 0; parts.clear();
    memset(keyDown, 0, sizeof(keyDown));
    memset(specDown, 0, sizeof(specDown));
    spaceHeld = spacePressed = stealPressed = false;
    giveCheck(0);
    freezeT = 1.4f;
    showMsg("GAME ON!", 1.0f, 0.6f, 0.15f, "Outscore the CPU before the buzzer");
    gstate = PLAYING;
    selBtn = 0;
}

void endOrOvertime() {
    if (pl[0].score == pl[1].score) {
        overtime = true; buzzer = false; gameTime = OT_LEN;
        showMsg("OVERTIME!", 1.0f, 0.85f, 0.2f, "30 more seconds");
        giveCheck(rand() % 2);
        freezeT = 1.4f;
    } else {
        gstate = GAMEOVER;
        selBtn = 0;
        excite = 1.0f;
    }
}

void updatePlaying(float dt) {
    if (freezeT > 0) freezeT -= dt;
    if (scoreDelay > 0) {
        scoreDelay -= dt;
        if (scoreDelay <= 0 && pendingCheck >= 0) {
            int pc = pendingCheck;
            pendingCheck = -1;
            if (!buzzer) giveCheck(pc);
        }
    }
    if (!buzzer && freezeT <= 0) {
        gameTime -= dt;
        if (gameTime <= 0) {
            gameTime = 0; buzzer = true; buzzerT = 0;
            pl[0].charging = pl[1].charging = false;
            if (!ball.shotLive) showMsg("TIME!", 1.0f, 0.85f, 0.2f);
        }
    }
    if (buzzer) {
        buzzerT += dt;
        if ((!ball.shotLive && scoreDelay <= 0 && buzzerT > 1.2f) || buzzerT > 5.0f) { endOrOvertime(); return; }
    } else if (ball.st == HELD && freezeT <= 0 && scoreDelay <= 0) {
        shotClock -= dt;
        if (shotClock <= 0) { shotClockViolation(); return; }
    }

    for (int i = 0; i < 2; i++) {
        Player& p = pl[i];
        p.stealCD -= dt; p.grabCD -= dt; p.reachT -= dt; p.stumbleT -= dt;
        p.shootPose = maxf(0.0f, p.shootPose - dt * 2.5f);
    }
    updateHuman(dt);
    updateAI(dt);

    // keep the players from overlapping
    float dx = pl[1].x - pl[0].x, dz = pl[1].z - pl[0].z, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.7f && d > 1e-4f) {
        float push = (0.7f - d) * 0.5f;
        pl[0].x -= dx / d * push; pl[0].z -= dz / d * push;
        pl[1].x += dx / d * push; pl[1].z += dz / d * push;
    }

    for (int i = 0; i < 2; i++) {
        Player& p = pl[i];
        if (p.dunking && ball.st == HELD && ball.owner == i && p.vy < 0.8f) releaseDunk(i);
        if (p.dunking && p.grounded() && p.vy <= 0) p.dunking = false;
    }

    if (ball.st == HELD && needsClear && isThree(pl[ball.owner].x, pl[ball.owner].z)) {
        needsClear = false;
        if (ball.owner == 0) setSub("Cleared! Go score");
    }
    updateBall(dt);
}

void updateCamera(float dt) {
    if (gstate == MENU) {
        float ang = menuT * 0.12f;
        camX = sinf(ang) * 15.0f; camY = 6.0f + sinf(menuT * 0.3f) * 0.8f; camZ = -1.0f + cosf(ang) * 15.0f;
        lookX = 0; lookY = 1.8f; lookZ = -2.0f;
        return;
    }
    const Player& p = pl[0];
    float k = clampf(dt * 3.0f, 0, 1);
    camX = lerpf(camX, p.x * 0.55f, k);
    camY = lerpf(camY, 6.0f, k);
    camZ = lerpf(camZ, clampf(p.z + 8.6f, 3.5f, 13.5f), k);
    lookX = lerpf(lookX, p.x * 0.6f, k);
    lookY = lerpf(lookY, 1.5f, k);
    lookZ = lerpf(lookZ, (p.z + RIM_Z) * 0.5f, k);
}

void update(float dt) {
    globalT += dt;
    excite = maxf(0.0f, excite - dt * 0.5f);
    netSwing = maxf(0.0f, netSwing - dt * 1.2f);
    flashT = maxf(0.0f, flashT - dt);
    shakeT = maxf(0.0f, shakeT - dt);
    bigMsgT = maxf(0.0f, bigMsgT - dt);
    subMsgT = maxf(0.0f, subMsgT - dt);

    if (gstate == MENU) {
        menuT += dt;
        pl[0].moveAmt = pl[1].moveAmt = 0;
        pl[0].animT += dt * 3; pl[1].animT += dt * 3;
        updateBall(dt);
    } else if (gstate == PLAYING) {
        updatePlaying(dt);
    } else if (gstate == GAMEOVER) {
        if (ball.st != HELD) updateBall(dt);
        excite = maxf(excite, 0.4f);
    }
    updateParticles(dt);
    updateCamera(dt);
    spacePressed = false;
    stealPressed = false;
}

// ----------------------------------------------------------------------------
//  Rendering
// ----------------------------------------------------------------------------
void setupLights() {
    GLfloat l0pos[] = { 0, 14, -1, 1 }, l0dif[] = { 0.85f, 0.8f, 0.74f, 1 }, l0amb[] = { 0.3f, 0.3f, 0.36f, 1 };
    GLfloat l1pos[] = { -0.4f, 0.7f, 1.0f, 0 }, l1dif[] = { 0.35f, 0.4f, 0.5f, 1 };
    glLightfv(GL_LIGHT0, GL_POSITION, l0pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, l0dif);
    glLightfv(GL_LIGHT0, GL_AMBIENT, l0amb);
    glLightfv(GL_LIGHT1, GL_POSITION, l1pos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, l1dif);
}

void drawScene() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(55.0, winW / (double)(winH > 0 ? winH : 1), 0.3, 150.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    float sx = 0, sy = 0;
    if (shakeT > 0) { sx = frange(-1, 1) * shakeT * 0.12f; sy = frange(-1, 1) * shakeT * 0.12f; }
    gluLookAt(camX + sx, camY + sy, camZ, lookX, lookY, lookZ, 0, 1, 0);
    glGetDoublev(GL_MODELVIEW_MATRIX, mvMat);
    glGetDoublev(GL_PROJECTION_MATRIX, prMat);
    glGetIntegerv(GL_VIEWPORT, viewport);

    setupLights();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
    glEnable(GL_LIGHTING);

    glCallList(listArena);
    drawFans();
    drawRibbons();
    drawJumbotron();
    glCallList(listCourt);
    drawFloorFX();
    drawHoop();

    for (int i = 0; i < 2; i++) {
        bool has = ball.st == HELD && ball.owner == i;
        bool def = ball.st == HELD && ball.owner == 1 - i;
        float bh = has ? clampf((ball.y - BALL_R - pl[i].y) / 0.85f, 0, 1) : 0;
        drawPlayer(pl[i], has, def, bh);
    }
    drawBall();
    drawTrail();
    if (gstate != MENU) drawMarker();
    drawParticles();
    drawGlass();
}

// ----------------------------------------------------------------------------
//  Buttons and menus
// ----------------------------------------------------------------------------
void layoutButtons() {
    buttons.clear();
    std::vector<int> ids;
    std::vector<std::string> labels;
    float cx = winW * 0.5f, top = winH * 0.5f;
    if (gstate == MENU) {
        ids.push_back(BTN_START);    labels.push_back("START GAME");
        ids.push_back(BTN_DIFF);     labels.push_back(std::string("DIFFICULTY: ") + DIFFS[difficulty].name);
        ids.push_back(BTN_CONTROLS); labels.push_back(showControls ? "HIDE CONTROLS" : "CONTROLS");
        ids.push_back(BTN_EXIT);     labels.push_back("EXIT");
        if (showControls) cx = winW * 0.28f;
        top = winH * 0.56f;
    } else if (gstate == PAUSED) {
        ids.push_back(BTN_RESUME); labels.push_back("RESUME");
        ids.push_back(BTN_MENU);   labels.push_back("MAIN MENU");
        top = winH * 0.52f;
    } else if (gstate == GAMEOVER) {
        ids.push_back(BTN_AGAIN); labels.push_back("PLAY AGAIN");
        ids.push_back(BTN_MENU);  labels.push_back("MAIN MENU");
        ids.push_back(BTN_EXIT);  labels.push_back("EXIT");
        top = winH * 0.38f;
    }
    float bw = 340, bh = 56, gap = 16;
    for (size_t i = 0; i < ids.size(); i++) {
        Button b;
        b.x = cx - bw * 0.5f;
        b.y = top - i * (bh + gap) - bh;
        b.w = bw; b.h = bh;
        b.label = labels[i];
        b.id = ids[i];
        buttons.push_back(b);
    }
    if (selBtn >= (int)buttons.size()) selBtn = 0;
}

void drawButtons() {
    for (size_t i = 0; i < buttons.size(); i++) {
        const Button& b = buttons[i];
        bool hl = ((int)i == selBtn);
        if (hl) {
            float g = 0.2f + 0.1f * sinf(globalT * 6);
            glColor4f(1.0f, 0.5f, 0.1f, g);
            roundRect(b.x - 7, b.y - 7, b.w + 14, b.h + 14, 18, true);
            glColor4f(0.95f, 0.42f, 0.1f, 0.95f);
        } else {
            glColor4f(0.06f, 0.08f, 0.16f, 0.88f);
        }
        roundRect(b.x, b.y, b.w, b.h, 12, true);
        glLineWidth(2);
        glColor4f(1, 1, 1, hl ? 0.9f : 0.25f);
        roundRect(b.x, b.y, b.w, b.h, 12, false);
        glColor3f(1, 1, 1);
        strokeCentered(b.x + b.w * 0.5f, b.y + b.h * 0.5f - 10, 21, b.label.c_str(), hl ? 3.0f : 2.2f);
    }
}

void drawControlsPanel(float x, float y) {
    float w = 470, h = 400;
    glColor4f(0.04f, 0.05f, 0.12f, 0.92f);
    roundRect(x, y - h, w, h, 14, true);
    glColor4f(1.0f, 0.55f, 0.15f, 0.8f);
    glLineWidth(2);
    roundRect(x, y - h, w, h, 14, false);
    float ty = y - 40;
    glColor3f(1.0f, 0.6f, 0.2f);
    bitmapText(x + 24, ty, "CONTROLS");
    const char* rows[][2] = {
        { "W A S D / Arrows", "Move" },
        { "SPACE hold + release", "Jump shot (release in the green)" },
        { "SPACE near the rim", "Layup, or dunk when running in" },
        { "SPACE on defense", "Jump to block or rebound" },
        { "E or F", "Steal attempt" },
        { "P or ESC", "Pause" } };
    ty -= 30;
    for (int i = 0; i < 6; i++) {
        glColor3f(1, 1, 1);
        bitmapText(x + 24, ty, rows[i][0], GLUT_BITMAP_HELVETICA_12);
        glColor3f(0.75f, 0.8f, 0.9f);
        bitmapText(x + 200, ty, rows[i][1], GLUT_BITMAP_HELVETICA_12);
        ty -= 22;
    }
    ty -= 14;
    glColor3f(0.35f, 0.7f, 1.0f);
    bitmapText(x + 24, ty, "RULES");
    const char* rules[] = {
        "2:00 game clock, 12 second shot clock",
        "2 points inside the arc, 3 points beyond it",
        "Perfect-release swish: +1 bonus point",
        "Shot-clock violation: -1 point and turnover",
        "After a rebound or steal, clear the ball",
        "    beyond the 3-point arc before scoring",
        "Tied at the buzzer: 30 seconds of overtime" };
    ty -= 28;
    for (int i = 0; i < 7; i++) {
        glColor3f(0.85f, 0.88f, 0.95f);
        bitmapText(x + 24, ty, rules[i], GLUT_BITMAP_HELVETICA_12);
        ty -= 21;
    }
}

void drawMenu() {
    begin2D();
    gradRect(0, 0, winW, winH, 0.02f, 0.02f, 0.06f, 0.78f, 0.02f, 0.02f, 0.06f, 0.3f);
    float cx = showControls ? winW * 0.28f : winW * 0.5f;

    // animated diagonal-stripe band behind the title
    float bandY = winH * 0.66f, bandH = 150;
    glColor4f(0.95f, 0.4f, 0.1f, 0.10f);
    glBegin(GL_QUADS);
    for (float x = -300 + fmodf(globalT * 40.0f, 40.0f); x < winW + 100; x += 40) {
        glVertex2f(x, bandY); glVertex2f(x + 18, bandY);
        glVertex2f(x + 18 + bandH * 0.6f, bandY + bandH); glVertex2f(x + bandH * 0.6f, bandY + bandH);
    }
    glEnd();
    glColor4f(1.0f, 0.55f, 0.15f, 0.7f);
    rect2D(0, bandY - 3, winW, 3);
    rect2D(0, bandY + bandH, winW, 3);

    float th = showControls ? 60.0f : 82.0f;
    strokeOutlined(cx, bandY + 62, th, "STREET HOOPS", 6, 1.0f, 0.55f, 0.15f, 1);
    strokeOutlined(cx, bandY + 16, th * 0.42f, "3D  1-ON-1 BASKETBALL", 3, 0.4f, 0.8f, 1.0f, 1);

    drawButtons();
    glColor4f(1, 1, 1, 0.55f);
    bitmapCentered(cx, 24, "Mouse, or Arrow keys + Enter", GLUT_BITMAP_HELVETICA_12);
    if (showControls) drawControlsPanel(winW * 0.53f, winH * 0.62f);
    end2D();
}

void formatClock(char* buf, float t) {
    if (t < 10.0f && t > 0) sprintf(buf, "%.1f", t);
    else { int s = (int)ceilf(t); sprintf(buf, "%d:%02d", s / 60, s % 60); }
}

void drawHUD() {
    begin2D();
    gradRect(0, winH - 150, winW, 150, 0, 0, 0, 0, 0, 0, 0, 0.55f);
    gradRect(0, 0, winW, 110, 0, 0, 0, 0.5f, 0, 0, 0, 0);

    // ---- scoreboard ----
    float cx = winW * 0.5f, pw = 560, ph = 96, px = cx - pw * 0.5f, py = winH - 16 - ph;
    glColor4f(0.04f, 0.05f, 0.1f, 0.9f);
    roundRect(px, py, pw, ph, 14, true);
    glLineWidth(2);
    glColor4f(1, 1, 1, 0.15f);
    roundRect(px, py, pw, ph, 14, false);
    glColor4f(0.95f, 0.38f, 0.1f, 0.95f);
    roundRect(px + 8, py + 8, 170, ph - 16, 10, true);
    glColor4f(0.15f, 0.35f, 0.85f, 0.95f);
    roundRect(px + pw - 178, py + 8, 170, ph - 16, 10, true);

    char buf[64];
    glColor3f(1, 1, 1);
    bitmapText(px + 22, py + ph - 30, "YOU", GLUT_BITMAP_HELVETICA_12);
    bitmapText(px + pw - 164, py + ph - 30, "CPU", GLUT_BITMAP_HELVETICA_12);
    sprintf(buf, "%d", pl[0].score); strokeOutlined(px + 100, py + 20, 46, buf, 4, 1, 1, 1, 1);
    sprintf(buf, "%d", pl[1].score); strokeOutlined(px + pw - 86, py + 20, 46, buf, 4, 1, 1, 1, 1);

    // possession dot
    if (ball.st == HELD) {
        float dx = ball.owner == 0 ? px + 164 : px + pw - 22;
        glColor3f(1.0f, 0.55f, 0.15f); circle2D(dx, py + ph - 26, 7);
        glColor3f(0.1f, 0.05f, 0.0f); glLineWidth(1.5f);
        glBegin(GL_LINES); glVertex2f(dx - 7, py + ph - 26); glVertex2f(dx + 7, py + ph - 26); glEnd();
    }

    // game clock
    formatClock(buf, gameTime);
    if (gameTime < 10.0f) strokeOutlined(cx, py + 44, 36, buf, 4, 1.0f, 0.35f, 0.3f, 1);
    else strokeOutlined(cx, py + 44, 36, buf, 4, 1.0f, 0.9f, 0.35f, 1);
    if (overtime) { glColor3f(1, 0.4f, 0.3f); bitmapCentered(cx, py + ph - 14, "OVERTIME", GLUT_BITMAP_HELVETICA_12); }

    // shot clock
    bool shotRunning = ball.st == HELD && !buzzer;
    sprintf(buf, "SHOT %02d", (int)ceilf(maxf(shotClock, 0)));
    glColor4f(0, 0, 0, 0.6f);
    roundRect(cx - 52, py + 10, 104, 26, 6, true);
    if (shotRunning && shotClock < 5) glColor3f(1.0f, 0.3f, 0.25f);
    else if (shotRunning) glColor3f(1.0f, 0.85f, 0.3f);
    else glColor3f(0.6f, 0.6f, 0.65f);
    bitmapCentered(cx, py + 17, buf, GLUT_BITMAP_HELVETICA_18);

    // ---- messages ----
    if (subMsgT > 0) {
        glColor4f(1, 1, 0.85f, clampf(subMsgT / 0.4f, 0, 1));
        bitmapCentered(cx, py - 28, subMsg);
    }
    if (ball.st == HELD && ball.owner == 0 && needsClear && gstate == PLAYING) {
        float a = 0.6f + 0.4f * sinf(globalT * 8);
        glColor4f(1.0f, 0.8f, 0.2f, a);
        bitmapCentered(cx, py - 54, "TAKE IT BACK  -  clear the ball beyond the 3-point arc");
    }
    if (bigMsgT > 0) {
        float a = clampf(bigMsgT / 0.4f, 0, 1);
        float pop = 1.0f + clampf((bigMsgT - 1.5f) * 1.6f, 0, 0.5f);
        strokeOutlined(cx, winH * 0.6f, 62 * pop, bigMsg.c_str(), 5, bigR, bigG, bigB, a);
        if (!bigSub.empty()) { glColor4f(1, 1, 1, a); bitmapCentered(cx, winH * 0.6f - 36, bigSub); }
    }

    // ---- shot meter beside the player ----
    if (gstate == PLAYING && pl[0].charging) {
        GLdouble sx, sy, sz;
        gluProject(pl[0].x, pl[0].y + 1.1, pl[0].z, mvMat, prMat, viewport, &sx, &sy, &sz);
        float bx = (float)sx + 55, by = (float)sy - 60, bw = 18, bh = 130;
        glColor4f(0, 0, 0, 0.65f);
        roundRect(bx - 5, by - 5, bw + 10, bh + 10, 6, true);
        float z0 = by + (IDEAL - PERFECT_W) * bh, z1 = by + (IDEAL + PERFECT_W) * bh;
        glColor4f(0.2f, 1.0f, 0.4f, 0.3f);
        rect2D(bx, z0, bw, z1 - z0);
        float c = pl[0].charge;
        if (fabsf(c - IDEAL) <= PERFECT_W) glColor3f(0.25f, 1.0f, 0.45f);
        else if (c < IDEAL) glColor3f(1.0f, 0.85f, 0.25f);
        else glColor3f(1.0f, 0.3f, 0.25f);
        rect2D(bx, by, bw, c * bh);
        glColor3f(0.25f, 1.0f, 0.45f);
        glLineWidth(2);
        glBegin(GL_LINES);
        glVertex2f(bx - 6, z0); glVertex2f(bx + bw + 6, z0);
        glVertex2f(bx - 6, z1); glVertex2f(bx + bw + 6, z1);
        glEnd();
    }
    // 3PT tag above the player
    if (gstate == PLAYING && ball.st == HELD && ball.owner == 0 && isThree(pl[0].x, pl[0].z)) {
        GLdouble sx, sy, sz;
        gluProject(pl[0].x, pl[0].y + 2.7, pl[0].z, mvMat, prMat, viewport, &sx, &sy, &sz);
        glColor3f(1.0f, 0.85f, 0.3f);
        bitmapCentered((float)sx, (float)sy, "3PT", GLUT_BITMAP_HELVETICA_12);
    }

    glColor4f(1, 1, 1, 0.55f);
    bitmapText(16, 16, "WASD / Arrows: move     SPACE: hold & release to shoot, jump on defense     E: steal     P: pause",
               GLUT_BITMAP_HELVETICA_12);
    sprintf(buf, "Difficulty: %s", DIFFS[difficulty].name);
    bitmapText(winW - 130.0f, 16, buf, GLUT_BITMAP_HELVETICA_12);

    if (flashT > 0) { glColor4f(1, 1, 1, flashT * 0.35f); rect2D(0, 0, winW, winH); }
    end2D();
}

void drawPause() {
    begin2D();
    glColor4f(0, 0, 0, 0.55f);
    rect2D(0, 0, winW, winH);
    strokeOutlined(winW * 0.5f, winH * 0.62f, 70, "PAUSED", 6, 1.0f, 0.6f, 0.15f, 1);
    drawButtons();
    end2D();
}

void drawGameOver() {
    begin2D();
    glColor4f(0.01f, 0.02f, 0.05f, 0.72f);
    rect2D(0, 0, winW, winH);
    float cx = winW * 0.5f;
    bool win = pl[0].score > pl[1].score;
    if (win) strokeOutlined(cx, winH * 0.8f, 86, "YOU WIN!", 7, 1.0f, 0.8f, 0.2f, 1);
    else strokeOutlined(cx, winH * 0.8f, 86, "CPU WINS", 7, 0.4f, 0.65f, 1.0f, 1);
    char buf[96];
    sprintf(buf, "YOU  %d  -  %d  CPU", pl[0].score, pl[1].score);
    strokeOutlined(cx, winH * 0.71f, 38, buf, 3.5f, 1, 1, 1, 1);

    float y = winH * 0.63f;
    glColor3f(1.0f, 0.6f, 0.2f);  bitmapCentered(cx - 170, y, "YOU");
    glColor3f(0.4f, 0.65f, 1.0f); bitmapCentered(cx + 170, y, "CPU");
    const char* labels[4] = { "FIELD GOALS", "3-POINTERS", "STEALS", "BLOCKS" };
    for (int r = 0; r < 4; r++) {
        y -= 28;
        char a[32], b[32];
        if (r == 0) { sprintf(a, "%d / %d", pl[0].fgm, pl[0].fga); sprintf(b, "%d / %d", pl[1].fgm, pl[1].fga); }
        if (r == 1) { sprintf(a, "%d", pl[0].tpm); sprintf(b, "%d", pl[1].tpm); }
        if (r == 2) { sprintf(a, "%d", pl[0].steals); sprintf(b, "%d", pl[1].steals); }
        if (r == 3) { sprintf(a, "%d", pl[0].blocks); sprintf(b, "%d", pl[1].blocks); }
        glColor3f(0.75f, 0.78f, 0.88f); bitmapCentered(cx, y, labels[r], GLUT_BITMAP_HELVETICA_12);
        glColor3f(1, 1, 1); bitmapCentered(cx - 170, y, a); bitmapCentered(cx + 170, y, b);
    }
    drawButtons();
    end2D();
}

void display() {
    glClearColor(0.03f, 0.035f, 0.08f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawScene();
    layoutButtons();
    if (gstate == MENU) drawMenu();
    else if (gstate == GAMEOVER) drawGameOver();
    else {
        drawHUD();
        if (gstate == PAUSED) drawPause();
    }
    glutSwapBuffers();
}

// ----------------------------------------------------------------------------
//  Input
// ----------------------------------------------------------------------------
void activate(int id) {
    switch (id) {
    case BTN_START:
    case BTN_AGAIN:    startGame(); break;
    case BTN_DIFF:     difficulty = (difficulty + 1) % 3; break;
    case BTN_CONTROLS: showControls = !showControls; break;
    case BTN_EXIT:     exit(0); break;
    case BTN_RESUME:   gstate = PLAYING; break;
    case BTN_MENU:     gstate = MENU; setupMenuScene(); selBtn = 0; break;
    }
}

void keyDownCB(unsigned char k, int, int) {
    unsigned char lk = (unsigned char)tolower(k);
    if (gstate == PLAYING) {
        if (k == ' ') { if (!spaceHeld) spacePressed = true; spaceHeld = true; }
        if (lk == 'e' || lk == 'f') stealPressed = true;
        if (lk == 'p' || k == 27) { gstate = PAUSED; selBtn = 0; }
        keyDown[lk] = true;
        return;
    }
    if (gstate == PAUSED && (lk == 'p' || k == 27)) { gstate = PLAYING; return; }
    if (gstate == MENU && k == 27) { if (showControls) showControls = false; else exit(0); return; }
    if (gstate == GAMEOVER && k == 27) { activate(BTN_MENU); return; }
    if (k == 13 || k == ' ') {
        layoutButtons();
        if (selBtn >= 0 && selBtn < (int)buttons.size()) activate(buttons[selBtn].id);
    }
}
void keyUpCB(unsigned char k, int, int) {
    keyDown[(unsigned char)tolower(k)] = false;
    if (k == ' ') spaceHeld = false;
}
void specialDownCB(int k, int, int) {
    if (k >= 0 && k < 256) specDown[k] = true;
    if (gstate != PLAYING) {
        layoutButtons();
        int n = (int)buttons.size();
        if (n == 0) return;
        if (k == GLUT_KEY_UP) selBtn = (selBtn - 1 + n) % n;
        if (k == GLUT_KEY_DOWN) selBtn = (selBtn + 1) % n;
    }
}
void specialUpCB(int k, int, int) { if (k >= 0 && k < 256) specDown[k] = false; }

void mouseCB(int button, int state, int x, int y) {
    if (button != GLUT_LEFT_BUTTON || state != GLUT_DOWN || gstate == PLAYING) return;
    layoutButtons();
    float my = (float)(winH - y);
    for (size_t i = 0; i < buttons.size(); i++) {
        const Button& b = buttons[i];
        if (x >= b.x && x <= b.x + b.w && my >= b.y && my <= b.y + b.h) { activate(b.id); return; }
    }
}
void passiveCB(int x, int y) {
    if (gstate == PLAYING) return;
    layoutButtons();
    float my = (float)(winH - y);
    for (size_t i = 0; i < buttons.size(); i++) {
        const Button& b = buttons[i];
        if (x >= b.x && x <= b.x + b.w && my >= b.y && my <= b.y + b.h) selBtn = (int)i;
    }
}

void reshapeCB(int w, int h) {
    winW = w; winH = h > 0 ? h : 1;
    glViewport(0, 0, winW, winH);
}

void timerCB(int) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastMs) / 1000.0f;
    lastMs = now;
    if (dt > 0.05f) dt = 0.05f;
    if (dt < 0) dt = 0;
    update(dt);
    glutPostRedisplay();
    glutTimerFunc(16, timerCB, 0);
}

void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glEnable(GL_POINT_SMOOTH);
#if USE_MSAA
    glEnable(GL_MULTISAMPLE);
#endif
    GLfloat fogCol[] = { 0.03f, 0.035f, 0.08f, 1 };
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, fogCol);
    glFogf(GL_FOG_START, 28.0f);
    glFogf(GL_FOG_END, 70.0f);
    quad = gluNewQuadric();
    gluQuadricNormals(quad, GLU_SMOOTH);
    buildCourtList();
    buildArenaList();
    initFans();
    setupMenuScene();
}

int main(int argc, char** argv) {
    srand((unsigned)time(0));
    glutInit(&argc, argv);
#if USE_MSAA
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_MULTISAMPLE);
#else
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
#endif
    glutInitWindowSize(winW, winH);
    glutInitWindowPosition(60, 40);
    glutCreateWindow("Street Hoops 3D");
    initGL();
    glutDisplayFunc(display);
    glutReshapeFunc(reshapeCB);
    glutKeyboardFunc(keyDownCB);
    glutKeyboardUpFunc(keyUpCB);
    glutSpecialFunc(specialDownCB);
    glutSpecialUpFunc(specialUpCB);
    glutMouseFunc(mouseCB);
    glutPassiveMotionFunc(passiveCB);
    glutIgnoreKeyRepeat(1);
    lastMs = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, timerCB, 0);
    glutMainLoop();
    return 0;
}
