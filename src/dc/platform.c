#include "common.h"
#include "platformdefs.h"
#include "runner_mouse.h"
#include "gettime.h"

#include <kos.h>

static Runner* g_runner = NULL;

static int32_t g_width = 640;
static int32_t g_height = 480;

bool platformInit(int32_t reqW, int32_t reqH, const char* title, bool headless, bool fullscreen){
    (void)reqW;
    (void)reqH;
    (void)title;
    (void)headless;
    (void)fullscreen;

    g_width = 640;
    g_height = 480;

    return true;
}


void platformExit(void){

}


void platformInitFunctions(Runner* runner){
    g_runner = runner;
    runner->setCursor = NULL;
    runner->currentCursor = GML_CR_DEFAULT;
}


bool platformGetWindowSize(int32_t* outW, int32_t* outH){
    if (outW)
        *outW = g_width;

    if (outH)
        *outH = g_height;

    return true;
}


bool platformGetScaledWindowSize(int32_t* outW, int32_t* outH){
    return platformGetWindowSize(outW, outH);
}


void platformSetWindowSize(int32_t width, int32_t height){
    if (width > 0)
        g_width = width;

    if (height > 0)
        g_height = height;
}


void platformSetWindowTitle(const char* title){
    (void)title;
}


void platformGetMousePos(double* xPos, double* yPos){
    if (xPos)
        *xPos = 0.0;

    if (yPos)
        *yPos = 0.0;
}


void platformSwapBuffers(void) {
}


void* platformGetProcAddress(const char* name){
    (void)name;

    return NULL;
}


typedef struct {
    uint32_t mask;
    int32_t gmlKey;
} keymap;

static const keymap keymapvar[] = {
    //Controls for SIN_GAL: Pre-Lucid
    { CONT_A, 'O' }, //JUMP
    { CONT_B, 'L' }, //BACK
    { CONT_X, 'I' }, //MENU
    { CONT_Y, 'K' }, //MENU
    { CONT_START, VK_SPACE }, //MENU
    { CONT_DPAD_LEFT, 'A'  }, //LEFT
    { CONT_DPAD_RIGHT, 'D' }, //RIGHT
    { CONT_DPAD_UP, 'W'    }, //UP
    { CONT_DPAD_DOWN, 'S'  }, //DOWN
};

maple_device_t *cont;
cont_state_t *state;

bool platformHandleEvents(void) {
    cont = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    state = (cont_state_t *)maple_dev_status(cont);
    uint32_t pressed = state->buttons;
    uint32_t released = pressed && !state->buttons; //placeholder

    for (size_t i = 0; i < sizeof(keymapvar) / sizeof(keymapvar[0]); i++){
        if (pressed & keymapvar[i].mask)
            RunnerKeyboard_onKeyDown(g_runner->keyboard, keymapvar[i].gmlKey);

        if (released & keymapvar[i].mask)
            RunnerKeyboard_onKeyUp(g_runner->keyboard, keymapvar[i].gmlKey);
    }
    
    return false;
}


void platformSleepUntil(uint64_t targetTime){
    while (nowNanos() < targetTime){
        thd_sleep(10);
    }
}