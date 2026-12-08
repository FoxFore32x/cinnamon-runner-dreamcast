#include <kos.h>

#include "../data_win.h"
#include "../json_reader.h"
#include "../json_writer.h"
#include "../log.h"
#include "../runner.h"
#include "../runner_keyboard.h"
#include "platformdefs.h"
#include "loop.h"
#include "../utils.h"
#include "../vm.h"
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*#include "../audio/wii/wii_audio_system.h"
#include "default_font_renderer.h"
#include "wii_log.h"
#include "wii_file_system.h"
#include "wii_gamepad.h"
#include "wii_overlay.h"
#include "wii_renderer.h"
#include "stb_ds.h"
#include <fat.h>
#include <gccore.h>
#include <ogc/conf.h>
#include <ogc/pad.h>
#include <ogc/system.h>
#include <ogc/lwp_watchdog.h>
#include <wiiuse/wpad.h>*/

#define LOG_BUFFER_SIZE 1024

void platformLog(const logType type, const char *format, va_list va){
    const char* colourPrefix = ANSI_COLOUR_CODE_RESET;
    const char* textPrefix = "";
    char buffer[LOG_BUFFER_SIZE];
    
    switch (type) {
        case LOG_TYPE_NORMAL:
            break;
        case LOG_TYPE_WARNING:
            colourPrefix = ANSI_COLOUR_CODE_BOLD_YELLOW;
            textPrefix = "Warning: ";
            break;
        case LOG_TYPE_ERROR:
            colourPrefix = ANSI_COLOUR_CODE_BOLD_RED;
            textPrefix = "Error: ";
            break;
        case LOG_TYPE_DEBUG:
            colourPrefix = ANSI_COLOUR_CODE_BOLD_PURPLE;
            textPrefix = "Debug: ";
            break;
    }
    int written = snprintf(buffer, sizeof(buffer), "%s", textPrefix);
    
    if (written >= 0 && written < (int)sizeof(buffer)) {
        vsnprintf(buffer + written, (int)sizeof(buffer) - written, format, va);
    }
    buffer[sizeof(buffer) - 1] = '\0';

    iprintf("%s%s%s", colourPrefix, buffer, ANSI_COLOUR_CODE_RESET);
}

int main(int argc, char* argv[]){
    //Init your platform stuff here (not renderer stuff!!)

    CommandLineArgs args = {0};

#ifdef ENABLE_VM_TRACING
    args.traceBytecodeAfterFrame = 0;
#endif
    args.speedMultiplier = 1.0;
    args.fastForwardSpeed = 0.0;
    args.osType = OS_WINDOWS;
    args.profilerFramesBetween = 0;
    args.dataWinPath = "Cool/Path/To/Game/And/Shi";
    args.saveFolder = "Cool/Path/To/Save/And/Shi";
    args.lazyTextures = true;
    args.lazyRooms = true;
    args.lazyAudio = true;
    //args.lazyCode = true; 
    args.eagerRooms = NULL;
    args.exitAtFrame = -1;
    args.renderer = SOFTWARE; //Noop renderer for testings
    args.loadType = DATAWINLOADTYPE_LOAD_PER_CHUNK;


    //This is the main butterscotch loop that actually does the stuff
    int ret = loop(args, argv[0]);
    freeCommandLineArgs(&args);
    return ret;
}