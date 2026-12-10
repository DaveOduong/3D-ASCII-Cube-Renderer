#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#include <windows.h>
#include <conio.h>

void sleep_ms(int ms) { Sleep(ms); }

int quit_requested(void) {
    if (_kbhit()) {
        int ch = _getch();
        return ch == 'q' || ch == 'Q';
    }
    return 0;
}

void setup_terminal(void) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(h, &mode))
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}

#else
#include <unistd.h>
#include <termios.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <time.h>

static struct termios old_terminal;
static int terminal_active = 0;

void restore_terminal(void) {
    if (terminal_active) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old_terminal);
        terminal_active = 0;
    }
    printf("\033[0m\033[?25h");
}

void setup_terminal(void) {
    struct termios new_terminal;
    if (tcgetattr(STDIN_FILENO, &old_terminal) == 0) {
        new_terminal = old_terminal;
        new_terminal.c_lflag &= ~(ICANON | ECHO);
        new_terminal.c_cc[VMIN] = 0;
        new_terminal.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &new_terminal) == 0) {
            terminal_active = 1;
            atexit(restore_terminal);
        }
    }
}

void sleep_ms(int ms) {
    struct timespec t;
    t.tv_sec = ms / 1000;
    t.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&t, NULL);
}

int quit_requested(void) {
    fd_set set;
    struct timeval timeout = {0, 0};
    char ch;

    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);

    if (select(STDIN_FILENO + 1, &set, NULL, NULL, &timeout) > 0) {
        if (read(STDIN_FILENO, &ch, 1) == 1)
            return ch == 'q' || ch == 'Q';
    }
    return 0;
}
#endif

#define MAX_WIDTH 80
#define MAX_HEIGHT 24

float A = 0, B = 0, C = 0;

float zBuffer[MAX_WIDTH * MAX_HEIGHT];
char buffer[MAX_WIDTH * MAX_HEIGHT];

const float cubeWidth = 15.0f;
const float distanceFromCam = 100.0f;
float K1 = 44.0f; 
const float incrementSpeed = 0.4f;

// Simple, clean ASCII gradient
const char *shades = " .:-=+*#%@";

float calculateX(float i, float j, float k) {
    return j * sinf(A) * sinf(B) * cosf(C) - k * cosf(A) * sinf(B) * cosf(C)
         + j * cosf(A) * sinf(C) + k * sinf(A) * sinf(C) + i * cosf(B) * cosf(C);
}

float calculateY(float i, float j, float k) {
    return j * cosf(A) * cosf(C) + k * sinf(A) * cosf(C)
         - j * sinf(A) * sinf(B) * sinf(C) + k * cosf(A) * sinf(B) * sinf(C)
         - i * cosf(B) * sinf(C);
}

float calculateZ(float i, float j, float k) {
    return k * cosf(A) * cosf(B) - j * sinf(A) * cosf(B) + i * sinf(B);
}

void calculateForSurface(float x, float y, float z, float nx, float ny, float nz, int width, int height) {
    float rotatedX = calculateX(x, y, z);
    float rotatedY = calculateY(x, y, z);
    float rotatedZ = calculateZ(x, y, z) + distanceFromCam;

    if (rotatedZ <= 0.1f) return;

    // Lighting calculation
    float normalX = calculateX(nx, ny, nz);
    float normalY = calculateY(nx, ny, nz);
    float normalZ = calculateZ(nx, ny, nz);

    float light = normalX * -0.4f + normalY * 0.7f + normalZ * -0.6f;
    float brightness = 0.18f + 0.82f * fmaxf(0.0f, light);

    float ooz = 1.0f / rotatedZ;

    int xp = (int)(width / 2.0f + K1 * ooz * rotatedX * 2.0f);
    int yp = (int)(height / 2.0f - K1 * ooz * rotatedY);

    if (xp >= 0 && xp < width && yp >= 0 && yp < height) {
        int idx = xp + yp * width;
        
        // Z-Buffer check
        if (ooz > zBuffer[idx]) {
            zBuffer[idx] = ooz;
            
            // Directly map brightness to character (saves a buffer pass)
            int shade = (int)(brightness * 9.0f);
            if (shade > 9) shade = 9;
            buffer[idx] = shades[shade];
        }
    }
}

void render_cube(int width, int height) {
    memset(buffer, ' ', sizeof(buffer));
    memset(zBuffer, 0, sizeof(zBuffer));

    for (float x = -cubeWidth; x < cubeWidth; x += incrementSpeed) {
        for (float y = -cubeWidth; y < cubeWidth; y += incrementSpeed) {
            calculateForSurface(x, y, -cubeWidth, 0, 0, -1, width, height);
            calculateForSurface(cubeWidth, y, x, 1, 0, 0, width, height);
            calculateForSurface(-cubeWidth, y, -x, -1, 0, 0, width, height);
            calculateForSurface(-x, y, cubeWidth, 0, 0, 1, width, height);
            calculateForSurface(x, -cubeWidth, -y, 0, -1, 0, width, height);
            calculateForSurface(x, cubeWidth, y, 0, 1, 0, width, height);
        }
    }
}

void display(int width, int height, int terminalWidth, int terminalHeight) {
    // Buffer big enough for a single frame + ANSI codes
    static char frame[MAX_WIDTH * MAX_HEIGHT + 1024];
    char *p = frame;

    int offsetX = (terminalWidth - width) / 2;
    int offsetY = (terminalHeight - height) / 2;

    p += sprintf(p, "\033[H"); // Move to top-left

    for (int i = 0; i < offsetY; i++) {
        *p++ = '\n';
    }

    for (int y = 0; y < height; y++) {
        if (offsetX > 0) {
            p += sprintf(p, "\033[%dC", offsetX); // Move right
        }

        for (int x = 0; x < width; x++) {
            *p++ = buffer[x + y * width];
        }
        
        // Clear to end of line, then move to next line
        *p++ = '\033'; *p++ = '['; *p++ = 'K'; *p++ = '\n';
    }

    // Clear everything below the cube
    *p++ = '\033'; *p++ = '['; *p++ = 'J';

    fwrite(frame, 1, p - frame, stdout);
    fflush(stdout);
}

int main(void) {
    // Crucial for smooth rendering in IDE consoles
    setvbuf(stdout, NULL, _IONBF, 0);

    int terminalWidth = MAX_WIDTH;
    int terminalHeight = MAX_HEIGHT;

    setup_terminal();

#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleScreenBufferInfo(h, &info)) {
        int w = info.srWindow.Right - info.srWindow.Left + 1;
        int h = info.srWindow.Bottom - info.srWindow.Top + 1;
        if (w > 0) terminalWidth = w;
        if (h > 0) terminalHeight = h;
    }
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
        if (ws.ws_col > 0) terminalWidth = ws.ws_col;
        if (ws.ws_row > 0) terminalHeight = ws.ws_row;
    }
#endif

    if (terminalWidth <= 0) terminalWidth = MAX_WIDTH;
    if (terminalHeight <= 0) terminalHeight = MAX_HEIGHT;

    int width = terminalWidth < MAX_WIDTH ? terminalWidth : MAX_WIDTH;
    int height = terminalHeight < MAX_HEIGHT ? terminalHeight : MAX_HEIGHT;

    if (width < 20) width = 20;
    if (height < 10) height = 10;

    if (height < MAX_HEIGHT) K1 *= ((float)height / MAX_HEIGHT);
    if (width < MAX_WIDTH) K1 *= ((float)width / MAX_WIDTH);

    printf("\033[2J\033[?25l"); // Clear screen, hide cursor

    while (!quit_requested()) {
        render_cube(width, height);
        display(width, height, terminalWidth, terminalHeight);

        A += 0.035f;
        B += 0.045f;
        C += 0.020f;

        sleep_ms(25);
    }

    printf("\033[0m\033[?25h\033[2J\033[H");
    printf("Animation stopped.\n");

    return 0;
}
