#include "common.h"
#include "platformdefs.h"
#include "runner_mouse.h"
#include "gettime.h"

static Runner* g_runner = NULL;

//Platform res
static int32_t g_width = 640;
static int32_t g_height = 480;

bool platformInit(int32_t reqW, int32_t reqH, const char* title, bool headless, bool fullscreen){
    (void)reqW;
    (void)reqH;
    (void)title;
    (void)headless;
    (void)fullscreen;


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


void platformSwapBuffers(void){

}


void* platformGetProcAddress(const char* name){
    (void)name;

    return NULL;
}

//The input loop
bool platformHandleEvents(void) {

}

//THIS CAUSED SO MANY ISSUES WITH THE DS BTW!! MAKE SURE YOU ADD THIS OR YOU WILL BE IN A WORLD OF PAIN!! (for example it would lead to the game freezing after after a couple frames, sometimes not! was random!!)
void platformSleepUntil(uint64_t targetTime){

}