#include "dreamcast_renderer.h"

#include "common.h"
#include "renderer.h"
#include "runner.h"
#include "data_win.h"
#include "utils.h"
#include "log.h"

#include <stdlib.h>
#include <string.h>

#include <kos.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <arch/cache.h>

static uint16_t* framebuffer = NULL;   // VRAM
static uint16_t* backbuffer  = NULL;   // main RAM
static const char** tpagToName = NULL;
static int* tpagToFrame = NULL;

// Text console shown on the top screen (main engine, layer 0)
//static PrintConsole topConsole;
static uint16_t textMap[32 * 24];   // this frame's text, copied to VRAM after vblank

//Cache stuff
static uint32_t* texStamp = NULL;
static uint32_t texPageCount = 0;
static uint32_t texClock = 0;
static size_t texCacheBytes = 0;


#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480

// Helpers
static void dcEnsureSurfaceCapacity(DCRenderer *dc, uint32_t needed) {
    if (needed <= dc->surfaceCapacity) return;
    uint32_t newCap = dc->surfaceCapacity ? dc->surfaceCapacity * 2 : 16;
    while (newCap < needed) newCap *= 2;
    dc->surfaceWidths = (int32_t *)safeRealloc(dc->surfaceWidths, newCap * sizeof(int32_t));
    dc->surfaceHeights = (int32_t *)safeRealloc(dc->surfaceHeights, newCap * sizeof(int32_t));
    dc->surfaceExistsFlag = (bool *)safeRealloc(dc->surfaceExistsFlag, newCap * sizeof(bool));
    for (uint32_t i = dc->surfaceCapacity; i < newCap; i++) {
        dc->surfaceWidths[i] = 0;
        dc->surfaceHeights[i] = 0;
        dc->surfaceExistsFlag[i] = false;
    }
    dc->surfaceCapacity = newCap;
    if (needed > dc->surfaceCount) dc->surfaceCount = needed;
}

// ===[ Vtable stubs ]===

static void dcInit(Renderer *renderer, DataWin *dataWin) {
    renderer->dataWin = dataWin;
    Matrix4f world;
    Matrix4f_identity(&world);
    renderer->gmlMatrices[MATRIX_WORLD] = world;

    //Add all texture names to the list
    tpagToName = calloc(dataWin->tpag.count, sizeof(char*));
    tpagToFrame = calloc(dataWin->tpag.count, sizeof(int));
    for (uint32_t i = 0; i < dataWin->sprt.count; i++){
        Sprite* sprites = &dataWin->sprt.sprites[i];

        //For each frame in the sprite w
        for (uint32_t frame = 0; frame < sprites->textureCount; frame++){
            int32_t idx = sprites->tpagIndices[frame];
            tpagToName[idx] = sprites->name;
            tpagToFrame[idx] = (int)frame;
        }
    }

    DCRenderer* dc = (DCRenderer*)renderer;
    dc->texPixels = calloc(dataWin->tpag.count, sizeof(uint16_t*));
    dc->texW = calloc(dataWin->tpag.count, sizeof(int));
    dc->texH = calloc(dataWin->tpag.count, sizeof(int));
    texPageCount = dataWin->tpag.count;
    texStamp = calloc(texPageCount, sizeof(uint32_t));

    vid_set_mode(DM_640x480, PM_RGB565);
    vid_set_dithering(false);

    pvr_init_defaults();
    pvr_txr_set_stride(640);
    pvr_set_vertical_scale(1.0f);
    /*videoSetMode(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    PrintConsole *logConsole = consoleSelect(&topConsole);
    consoleInit(&topConsole, 0, BgType_Text4bpp, BgSize_T_256x256, 4, 0, true, true);
    consoleSelect(logConsole);*/

    // Bitmap on layer 3, starting at 16 KB (base 1) so it doesn't overwrite the console
    /*int bg = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 1, 0);
    framebuffer = (uint16_t*)bgGetGfxPtr(bg);
    backbuffer  = (uint16_t*)malloc(256 * 192 * sizeof(uint16_t));
    if (!backbuffer)
        exit(1);
    logInfo("dc renderer initialized\n");*/
}

static void dcDestroy(Renderer *renderer) {
    DCRenderer *dc = (DCRenderer *)renderer;
    free(dc->surfaceWidths);
    free(dc->surfaceHeights);
    free(dc->surfaceExistsFlag);
    free(dc);
}

static void dcBeginFrame(Renderer *renderer, int32_t gameW, int32_t gameH, int32_t windowW, int32_t windowH){
    //dmaFillHalfWords(PVR_PACK_COLOR(0, 0, 0, 0) | BIT(15), backbuffer, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint16_t));

    // Clear last frame's text in RAM (tile 0 = blank); VRAM map is updated after vblank
    memset(textMap, 0, sizeof(textMap));
}

static void dcEndFrameInit(Renderer *renderer){}
static void dcEndFrameEnd(Renderer *renderer){
    //DC_FlushRange(backbuffer, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint16_t));
    dcache_flush_range((uintptr_t)backbuffer, (uintptr_t)(SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint16_t)));
    //dmaCopyHalfWords(3, backbuffer, framebuffer, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint16_t));
    //swiWaitForVBlank();

    vid_waitvbl();

    // Update the text layer right after vblank starts so it never shows half-written
    //DC_FlushRange(textMap, sizeof(textMap));
    dcache_flush_range((uintptr_t)textMap, (uintptr_t)(sizeof(textMap)));
    //dmaCopyHalfWords(2, textMap, topConsole.fontBgMap, sizeof(textMap));
}
static void dcBeginView(Renderer *renderer, int32_t viewX, int32_t viewY, int32_t viewW, int32_t viewH, int32_t portX, int32_t portY, int32_t portW, int32_t portH, float viewAngle){
    DCRenderer* dc = (DCRenderer*)renderer;

    //Set current viewport size
    dc->viewX = viewX;
    dc->viewY = viewY;

    //Set current viewport size
    dc->scaleX = (float)SCREEN_WIDTH / (float)viewW;
    dc->scaleY = (float)SCREEN_HEIGHT / (float)viewH;

    //Set current viewport offset
    dc->offsetX = portX;
    dc->offsetY = portY;
}

static void dcEndView(Renderer *renderer) {}
static void dcApplyProjection(Renderer *renderer, const Matrix4f *viewMatrix, const Matrix4f *projectionMatrix) {}
static void dcBeginGUI(Renderer *renderer, int32_t guiW, int32_t guiH, int32_t portX, int32_t portY, int32_t portW, int32_t portH, int32_t targetSurfaceId) {}
static void dcSetGuiProjection(Renderer *renderer, int32_t guiW, int32_t guiH, int32_t portW, int32_t portH, bool renderingToUserSurface) {}
static void dcEndGUI(Renderer *renderer) {}

//Load the image bin file and add it cache if not already there
static const uint16_t* GetPixelData(DCRenderer *dc, int32_t texturePageId, int *outW, int *outH){
    //Load into cache array if not there already
    if (!dc->texPixels[texturePageId]){
        //Create path
        char path[64];
        
        //Load from nitro if there, else load from sd
        struct stat buffer;
        if (stat("/cd/sprites", &buffer) == 0){
            snprintf(path, sizeof(path), "/cd/sprites/%s.bin", tpagToName[texturePageId]); //For example nitro:/sprites/spr_maincharau.bin
        }
        uint16_t* PixelData = NULL;
        pvr_ptr_t tex;
        int w = 0;
        int h = 0;
        dc_load_bin_5551(path, tpagToFrame[texturePageId], &PixelData, &w, &h); //Load pixel data

        //Failed to load the sprite
        if (!PixelData){
            *outW = 0;
            *outH = 0;
            return NULL;
        }

        //Add to cache
        dc->texPixels[texturePageId] = PixelData;
        dc->texW[texturePageId] = w;
        dc->texH[texturePageId] = h;
        texCacheBytes += (size_t)w * h * 2;

        //If we're over the max amount, unload textures until we're good
        while (texCacheBytes > (32*1024)){
            int victim = -1; //Which entry is being killed

            for (int i = 0; i < (int)texPageCount; i++){
                if (i == texturePageId || !dc->texPixels[i])
                    continue;

                if (victim == -1 || texStamp[i] < texStamp[victim])
                    victim = i;
            }

            if (victim == -1)
                break;

            texCacheBytes -= (size_t)dc->texW[victim] * dc->texH[victim] * 2;
            free(dc->texPixels[victim]);
            dc->texPixels[victim] = NULL;
            dc->texW[victim] = 0;
            dc->texH[victim] = 0;
        }
    }

    texStamp[texturePageId] = texClock++; //Mark as used

    //Return array entry
    *outW = dc->texW[texturePageId]; //Set the outW set in arg to the textures width
    *outH = dc->texH[texturePageId]; //Set the outH set in arg to the textures height
    return dc->texPixels[texturePageId]; //Return pixel data
}

static void dcDrawSprite(Renderer *renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale, float yscale, float angleDeg, uint32_t color, float alpha) {
    DCRenderer* dc = (DCRenderer*)renderer;
    DataWin* dw = renderer->dataWin;

    //The sprite requested is out of the texture page bounds
    if (0 > tpagIndex || (uint32_t) tpagIndex >= dw->tpag.count)
        return;

    //Get which texture page index its at
    TexturePageItem* tpag = &dw->tpag.items[tpagIndex];

    // Get crop region from atlas entry (falls back to full bounding box if unmapped)
    float cropX = 0.0f, cropY = 0.0f;
    float cropW = (float) tpag->boundingWidth;
    float cropH = (float) tpag->boundingHeight;
    if (dc->atlasTPAGCount > (uint32_t) tpagIndex) {
        AtlasTPAGEntry* entry = &dc->atlasTPAGEntries[tpagIndex];

        //The texture was invalid(?)
        if (entry->atlasId != 0xFFFF) {
            cropX = (float) entry->cropX;
            cropY = (float) entry->cropY;
            cropW = (float) entry->cropW;
            cropH = (float) entry->cropH;
        }
    }

    
    // Compute 4 screen-space corners (tristrip Z-pattern: top-left, top-right, bottom-left, bottom-right)
    // sx0/sy0 = top-left, sx1/sy1 = top-right, sx2/sy2 = bottom-left, sx3/sy3 = bottom-right
    float sx0, sy0, sx1, sy1, sx2, sy2, sx3, sy3;

    /*
    I'll worry about rotation later...
    bool hasRotation = angleDeg != 0.0f;
    if (hasRotation) {
        // Rotated: compute 4 transformed corners via matrix, same approach as the GLFW renderer
        // Position the cropped region within the original bounding box
        float localX0 = cropX - originX;
        float localY0 = cropY - originY;
        float localX1 = cropX + cropW - originX;
        float localY1 = cropY + cropH - originY;

        // Build 2D transform: T(x,y) * R(-angleDeg) * S(xscale, yscale)
        // Negate angle because Y-down coordinate system
        float angleRad = -angleDeg * ((float) M_PI / 180.0f);
        Matrix4f transform;
        Matrix4f_setTransform2D(&transform, x, y, xscale, yscale, angleRad);

        float gx0, gy0, gx1, gy1, gx2, gy2, gx3, gy3;
        Matrix4f_transformPoint(&transform, localX0, localY0, &gx0, &gy0); // top-left
        Matrix4f_transformPoint(&transform, localX1, localY0, &gx1, &gy1); // top-right
        Matrix4f_transformPoint(&transform, localX0, localY1, &gx2, &gy2); // bottom-left
        Matrix4f_transformPoint(&transform, localX1, localY1, &gx3, &gy3); // bottom-right

        // Apply view offset and scale
        sx0 = (gx0 - (float) gs->viewX) * gs->scaleX + gs->offsetX;
        sy0 = (gy0 - (float) gs->viewY) * gs->scaleY + gs->offsetY;
        sx1 = (gx1 - (float) gs->viewX) * gs->scaleX + gs->offsetX;
        sy1 = (gy1 - (float) gs->viewY) * gs->scaleY + gs->offsetY;
        sx2 = (gx2 - (float) gs->viewX) * gs->scaleX + gs->offsetX;
        sy2 = (gy2 - (float) gs->viewY) * gs->scaleY + gs->offsetY;
        sx3 = (gx3 - (float) gs->viewX) * gs->scaleX + gs->offsetX;
        sy3 = (gy3 - (float) gs->viewY) * gs->scaleY + gs->offsetY;
    } else {*/
        // Axis-aligned: simple rect math
        // Position the cropped region within the original bounding box
        float gameX1 = x + (cropX - originX) * xscale;
        float gameY1 = y + (cropY - originY) * yscale;
        float gameX2 = x + (cropX + cropW - originX) * xscale;
        float gameY2 = y + (cropY + cropH - originY) * yscale;

        // Apply view offset and scale
        sx0 = (gameX1 - (float) dc->viewX) * dc->scaleX + dc->offsetX;
        sy0 = (gameY1 - (float) dc->viewY) * dc->scaleY + dc->offsetY;
        sx1 = (gameX2 - (float) dc->viewX) * dc->scaleX + dc->offsetX;
        sy1 = (gameY1 - (float) dc->viewY) * dc->scaleY + dc->offsetY;
        sx2 = (gameX1 - (float) dc->viewX) * dc->scaleX + dc->offsetX;
        sy2 = (gameY2 - (float) dc->viewY) * dc->scaleY + dc->offsetY;
        sx3 = (gameX2 - (float) dc->viewX) * dc->scaleX + dc->offsetX;
        sy3 = (gameY2 - (float) dc->viewY) * dc->scaleY + dc->offsetY;
    //}

    

    //Cull off screen sprites
    float minSX = fminf(fminf(sx0, sx1), fminf(sx2, sx3));
    float maxSX = fmaxf(fmaxf(sx0, sx1), fmaxf(sx2, sx3));
    float minSY = fminf(fminf(sy0, sy1), fminf(sy2, sy3));
    float maxSY = fmaxf(fmaxf(sy0, sy1), fmaxf(sy2, sy3));
    if (maxSX < 0.0f || minSX > SCREEN_WIDTH || maxSY < 0.0f || minSY > SCREEN_HEIGHT)
        return;
    
    //Get texture page pixel data
    int texW = 0;
    int texH = 0;
    const uint16_t* TexturePagePixels = GetPixelData(dc, tpagIndex, &texW, &texH); //Get textures pixels

    //Failed to load the texture page
    if (!TexturePagePixels){
        //logError("FAILED TO LOAD TEXTURE PAGE PIXELS! skipping drawing...\n"); //Make this draw a square later and only print once, never again
        return;
    }

    sx0 = (x + (0 - originX) * xscale - (float) dc->viewX) * dc->scaleX + dc->offsetX;
    sy0 = (y + (0 - originY) * yscale - (float) dc->viewY) * dc->scaleY + dc->offsetY;
    sx1 = (x + (texW - originX) * xscale - (float) dc->viewX) * dc->scaleX + dc->offsetX;
    sy2 = (y + (texH - originY) * yscale - (float) dc->viewY) * dc->scaleY + dc->offsetY;

    float dstW = sx1 - sx0;
    float dstH = sy2 - sy0;

    //Draw all pixle data from GetPixelData on screen
	for (int sy = sy0; sy < sy2; sy++)
	{
        //Don't wrap on the y
        if (!(sy >= 0 && sy < SCREEN_HEIGHT))
            continue;

        //logInfo("hi\n");
		int srcY = (int)((sy - sy0) * (float)texH / dstH);
        const uint16_t* src = TexturePagePixels + srcY * texW;
		uint16_t* dst = backbuffer + sy * SCREEN_WIDTH;

		for (int sx = sx0; sx < sx1; sx++)
		{
            //Don't wrap on the x
            if (!(sx >= 0 && sx < SCREEN_WIDTH))
                continue;

            int srcX = (int)((sx - sx0) * (float)texW / dstW);
            uint16_t c = src[srcX];
            if (c & BIT(15))   // opaque
                dst[sx] = c;
		}
	}
    
    //logInfo("X: %.2f, Y: %.2f\n", x, y);
}

static void dcDrawSpritePart(Renderer *renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x, float y, float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color, float alpha) {}
static void dcDrawSpritePartColor(Renderer *renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x, float y, float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color1, uint32_t color2, uint32_t color3, uint32_t color4, float alpha) {}
static void dcDrawSpritePos(Renderer *renderer, int32_t tpagIndex, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float alpha) {}

//Not acurate but does well enough for now (should do shading between the rect transitioning the colours)
static void dcDrawRectangleColor(Renderer *renderer, float x1, float y1, float x2, float y2, uint32_t color1, uint32_t color2, uint32_t color3, uint32_t color4, float alpha, bool outline){
    DCRenderer* dc = (DCRenderer*)renderer;

    uint8_t r = BGR_R(color1);
    uint8_t g = BGR_G(color1);
    uint8_t b = BGR_B(color1);

    float sx1 = (x1 - (float) dc->viewX) * dc->scaleX + dc->offsetX;
    float sy1 = (y1 - (float) dc->viewY) * dc->scaleY + dc->offsetY;
    float sx2 = (x2 - (float) dc->viewX) * dc->scaleX + dc->offsetX;
    float sy2 = (y2 - (float) dc->viewY) * dc->scaleY + dc->offsetY;

    //if (outline) {

    //} else {
        uint16_t c = PVR_PACK_COLOR(1, r >> 3, g >> 3, b >> 3) | BIT(15);
        for (int yy = (int)sy1; yy < (int)sy2; yy++){
            if (yy < 0 || yy >= SCREEN_HEIGHT)
                continue;

            for (int xx = (int)sx1; xx < (int)sx2; xx++){
                if (xx < 0 || xx >= SCREEN_WIDTH)
                    continue;

                backbuffer[yy * SCREEN_WIDTH + xx] = c;
            }
        }
    //}
}

static void dcDrawRectangle(Renderer *renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline){
    dcDrawRectangleColor(renderer, x1, y1, x2, y2, color, color, color, color, alpha, outline); //Pass to the color drawer
}

static void dcDrawLine(Renderer *renderer, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {}
static void dcDrawLineColor(Renderer *renderer, float x1, float y1, float x2, float y2, float width, uint32_t color1, uint32_t color2, float alpha) {}
static void dcDrawTriangle(Renderer *renderer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t color1, uint32_t color2, uint32_t color3, float alpha, bool outline) {}

static uint16_t textPal[16];
static int textPalCount = 1;

static void dcDrawTextColor(Renderer *renderer, const char *text, float x, float y, float xscale, float yscale, float angleDeg, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha, float lineSeparation){
    DCRenderer *dc = (DCRenderer *)renderer;

    int screenX = (int)((x - (float)dc->viewX) * dc->scaleX + dc->offsetX);
    int screenY = (int)((y - (float)dc->viewY) * dc->scaleY + dc->offsetY);

    // Skip anything off-screen (the console is 32x24 tiles of 8x8 px)
    if (screenX < 0 || screenY < 0 || screenX >= SCREEN_WIDTH || screenY >= SCREEN_HEIGHT)
        return;

    int cx = screenX / 8;
    int cy = screenY / 8;
    int col = cx;
    int row = cy;

    uint16_t colour = PVR_PACK_COLOR(1, BGR_R(c1) >> 3, BGR_G(c1) >> 3, BGR_B(c1) >> 3);
    int slot = -1;

    for (int i = 1; i < textPalCount; i++){
        if (textPal[i] == colour){
            slot = i;
            break;
        }
    }

    if (slot == -1){
        static int next = 1;
        if (textPalCount < 16)
            slot = textPalCount++;
        else{
            slot = next;
            next = (next % 15) + 1;
        }
        textPal[slot] = colour;
        //BG_PALETTE[slot * 16 + 15] = colour;

    }

    uint16_t pal = (uint16_t)(slot << 12);

    for (const char *p = text; *p; p++){
        if (*p == '\n'){ col = cx; row++; continue; }
        if (col >= 32) { col = cx; row++; }   // wrap back to the start column
        if (row >= 24) break;
        /*if (*p >= topConsole.font.asciiOffset)
            textMap[row * 32 + col] = pal | (uint16_t)(*p - topConsole.font.asciiOffset);
        */
        col++;
    }
}
static void dcDrawText(Renderer *renderer, const char *text, float x, float y, float xscale, float yscale, float angleDeg, float lineSeparation){
    dcDrawTextColor(renderer, text, x, y, xscale, yscale, angleDeg, renderer->drawColor, renderer->drawColor, renderer->drawColor, renderer->drawColor, renderer->drawAlpha, lineSeparation);
}
static void dcFlush(Renderer *renderer) {}
static void dcClearScreen(Renderer *renderer, uint32_t color, float alpha) {}

static int32_t dcCreateSpriteFromSurface(Renderer *renderer, int32_t surfaceID, int32_t x, int32_t y, int32_t w, int32_t h, bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    return -1;
}
static void dcDeleteSprite(Renderer *renderer, int32_t spriteIndex) {}

static BlendFactors dcGpuGetBlendFactors(Renderer *renderer) {
    DCRenderer *dc = (DCRenderer *)renderer;
    return dc->blendFactors;
}
static int32_t dcGpuGetBlendMode(Renderer *renderer) {
    DCRenderer *dc = (DCRenderer *)renderer;
    return dc->blendMode;
}
static void dcGpuSetBlendMode(Renderer *renderer, int32_t mode) {
    DCRenderer *dc = (DCRenderer *)renderer;
    dc->blendMode = mode;
}
static void dcGpuSetBlendModeExt(Renderer *renderer, int32_t sfactor, int32_t dfactor, int32_t sfactor_alpha, int32_t dfactor_alpha) {
    DCRenderer *dc = (DCRenderer *)renderer;
    dc->blendFactors.src = sfactor;
    dc->blendFactors.dst = dfactor;
    dc->blendFactors.srcAlpha = sfactor_alpha;
    dc->blendFactors.dstAlpha = dfactor_alpha;
}
static void dcGpuSetBlendEnable(Renderer *renderer, bool enable) {
    ((DCRenderer *)renderer)->blendEnable = enable;
}
static void dcGpuSetAlphaTestEnable(Renderer *renderer, bool enable) {
    ((DCRenderer *)renderer)->alphaTestEnable = enable;
}
static bool dcGpuGetAlphaTestEnable(Renderer *renderer) {
    return ((DCRenderer *)renderer)->alphaTestEnable;
}
static void dcGpuSetAlphaTestRef(Renderer *renderer, uint8_t ref) {
    ((DCRenderer *)renderer)->alphaTestRef = ref;
}
static void dcGpuSetColorWriteEnable(Renderer *renderer, bool red, bool green, bool blue, bool alpha) {
    DCRenderer *dc = (DCRenderer *)renderer;
    dc->colorWriteR = red;
    dc->colorWriteG = green;
    dc->colorWriteB = blue;
    dc->colorWriteA = alpha;
}
static void dcGpuGetColorWriteEnable(Renderer *renderer, bool *red, bool *green, bool *blue, bool *alpha) {
    DCRenderer *dc = (DCRenderer *)renderer;
    if (red) *red = dc->colorWriteR;
    if (green) *green = dc->colorWriteG;
    if (blue) *blue = dc->colorWriteB;
    if (alpha) *alpha = dc->colorWriteA;
}
static bool dcGpuGetBlendEnable(Renderer *renderer) {
    return ((DCRenderer *)renderer)->blendEnable;
}
static void dcGpuSetFog(Renderer *renderer, bool enable, uint32_t color, float start, float end) {
    DCRenderer *dc = (DCRenderer *)renderer;
    dc->fogEnable = enable;
    dc->fogColor = color;
}
static void dcDrawTile(Renderer *renderer, RoomTile *tile, float offsetX, float offsetY) {}
static void dcDrawSpriteTiled(Renderer *renderer, int32_t tpagIndex, float originX, float originY, float x, float y, float xscale, float yscale, bool tileX, bool tileY, float roomW, float roomH, uint32_t color, float alpha) {}

static int32_t dcCreateSurface(Renderer *renderer, int32_t width, int32_t height) {
    DCRenderer *dc = (DCRenderer *)renderer;
    uint32_t id = dc->surfaceCount;
    dcEnsureSurfaceCapacity(dc, id + 1);
    dc->surfaceWidths[id] = width;
    dc->surfaceHeights[id] = height;
    dc->surfaceExistsFlag[id] = true;
    return (int32_t)id;
}
static bool dcSurfaceExists(Renderer *renderer, int32_t surfaceID) {
    DCRenderer *dc = (DCRenderer *)renderer;
    if (surfaceID < 0 || (uint32_t)surfaceID >= dc->surfaceCount) return false;
    return dc->surfaceExistsFlag[surfaceID];
}
static bool dcSetRenderTarget(Renderer *renderer, int32_t surfaceID, bool implicitApplicationSurface) {
    if (surfaceID == APPLICATION_SURFACE_ID || surfaceID == RENDER_TARGET_HOST_FRAMEBUFFER) return true;
    return dcSurfaceExists(renderer, surfaceID);
}
static int32_t dcEnsureApplicationSurface(Renderer *renderer, int32_t width, int32_t height) {
    return APPLICATION_SURFACE_ID;
}
static float dcGetSurfaceWidth(Renderer *renderer, int32_t surfaceID) {
    DCRenderer *dc = (DCRenderer *)renderer;
    if (surfaceID < 0 || (uint32_t)surfaceID >= dc->surfaceCount) return 0.0f;
    if (!dc->surfaceExistsFlag[surfaceID]) return 0.0f;
    return (float)dc->surfaceWidths[surfaceID];
}
static float dcGetSurfaceHeight(Renderer *renderer, int32_t surfaceID) {
    DCRenderer *dc = (DCRenderer *)renderer;
    if (surfaceID < 0 || (uint32_t)surfaceID >= dc->surfaceCount) return 0.0f;
    if (!dc->surfaceExistsFlag[surfaceID]) return 0.0f;
    return (float)dc->surfaceHeights[surfaceID];
}
static void dcDrawSurface(Renderer *renderer, int32_t surfaceID, int32_t srcLeft, int32_t srcTop, int32_t srcWidth, int32_t srcHeight, float x, float y, float xscale, float yscale, float angleDeg, uint32_t color, float alpha) {}
static void dcDrawSurfaceColor(Renderer *renderer, int32_t surfaceID, int32_t srcLeft, int32_t srcTop, int32_t srcWidth, int32_t srcHeight, float x, float y, float xscale, float yscale, float angleDeg, uint32_t color1, uint32_t color2, uint32_t color3, uint32_t color4, float alpha) {}
static void dcDrawSurfaceTiled(Renderer *renderer, int32_t surfaceID, float x, float y, float xscale, float yscale, float roomW, float roomH, uint32_t color, float alpha) {}
static void dcSurfaceResize(Renderer *renderer, int32_t surfaceID, int32_t width, int32_t height) {
    DCRenderer *dc = (DCRenderer *)renderer;
    if (surfaceID < 0 || (uint32_t)surfaceID >= dc->surfaceCount) return;
    if (!dc->surfaceExistsFlag[surfaceID]) return;
    dc->surfaceWidths[surfaceID] = width;
    dc->surfaceHeights[surfaceID] = height;
}
static void dcSurfaceFree(Renderer *renderer, int32_t surfaceID) {
    DCRenderer *dc = (DCRenderer *)renderer;
    if (surfaceID < 0 || (uint32_t)surfaceID >= dc->surfaceCount) return;
    dc->surfaceExistsFlag[surfaceID] = false;
    dc->surfaceWidths[surfaceID] = 0;
    dc->surfaceHeights[surfaceID] = 0;
}
static void dcSurfaceCopy(Renderer *renderer, int32_t destSurfaceID, int32_t destX, int32_t destY, int32_t srcSurfaceID, int32_t srcX, int32_t srcY, int32_t srcW, int32_t srcH, bool part) {}
static bool dcSurfaceGetPixels(Renderer *renderer, int32_t surfaceID, uint8_t *outRGBA) {
    return false;
}
static void dcDrawTiledPart(Renderer *renderer, int32_t tpagIndex, int32_t srcX, int32_t srcY, int32_t srcW, int32_t srcH, float dstX, float dstY, float dstW, float dstH, uint32_t color, float alpha) {}

static void dcGpuSetShader(Renderer *renderer, int32_t shaderIndex) {
    renderer->currentShader = shaderIndex;
}
static void dcGpuResetShader(Renderer *renderer) {
    renderer->currentShader = -1;
}
static int32_t dcShaderGetUniform(Renderer *renderer, int32_t shaderIndex, char *uniform) {
    return -1;
}
static int32_t dcShaderGetSamplerIndex(Renderer *renderer, int32_t shaderIndex, char *uniform) {
    return -1;
}
static void dcShaderSetUniformF(Renderer *renderer, int32_t handle, int32_t count, float v1, float v2, float v3, float v4) {}
static void dcShaderSetUniformFArray(Renderer *renderer, int32_t handle, float *values, uint32_t count) {}
static void dcShaderSetUniformI(Renderer *renderer, int32_t handle, int32_t count, int32_t v1, int32_t v2, int32_t v3, int32_t v4) {}
static uint32_t dcSpriteGetTexture(Renderer *renderer, int32_t tpagIndex) {
    return 0;
}
static uint32_t dcSurfaceGetTexture(Renderer *renderer, int32_t surfaceID) {
    return 0;
}
static float dcTextureGetTexelWidth(Renderer *renderer, uint32_t texID) {
    return 1.0f;
}
static float dcTextureGetTexelHeight(Renderer *renderer, uint32_t texID) {
    return 1.0f;
}
static bool dcTextureGetUVs(Renderer *renderer, uint32_t texID, float *outUVs) {
    return false;
}
static void dcTextureSetStage(Renderer *renderer, int32_t slot, uint32_t texID) {}
static bool dcShaderIsCompiled(Renderer *renderer, int32_t shader) {
    return false;
}
static bool dcShadersSupported(void) {
    return false;
}
static void dcSetMatrix(Renderer *renderer, int32_t matrixType, Matrix4f matrix) {
    if (matrixType >= 0 && matrixType < MATRICES_MAX) renderer->gmlMatrices[matrixType] = matrix;
}
static void dcGpuSetTexFilter(Renderer *renderer, bool enable) {}

static RendererVtable dcVtable;

Renderer* DCRenderer_create(void) {
    DCRenderer *dc = (DCRenderer *)safeCalloc(1, sizeof(DCRenderer));
    dc->base.vtable = &dcVtable;
    dcVtable.init = dcInit;
    dcVtable.destroy = dcDestroy;
    dcVtable.beginFrame = dcBeginFrame;
    dcVtable.endFrameInit = dcEndFrameInit;
    dcVtable.endFrameEnd = dcEndFrameEnd;
    dcVtable.beginView = dcBeginView;
    dcVtable.endView = dcEndView;
    dcVtable.applyProjection = dcApplyProjection;
    dcVtable.beginGUI = dcBeginGUI;
    dcVtable.setGuiProjection = dcSetGuiProjection;
    dcVtable.endGUI = dcEndGUI;
    dcVtable.drawSprite = dcDrawSprite;
    dcVtable.drawSpritePart = dcDrawSpritePart;
    dcVtable.drawSpritePartColor = dcDrawSpritePartColor;
    dcVtable.drawSpritePos = dcDrawSpritePos;
    dcVtable.drawRectangle = dcDrawRectangle;
    dcVtable.drawRectangleColor = dcDrawRectangleColor;
    dcVtable.drawLine = dcDrawLine;
    dcVtable.drawTriangle = dcDrawTriangle;
    dcVtable.drawLineColor = dcDrawLineColor;
    dcVtable.drawText = dcDrawText;
    dcVtable.drawTextColor = dcDrawTextColor;
    dcVtable.flush = dcFlush;
    dcVtable.clearScreen = dcClearScreen;
    dcVtable.createSpriteFromSurface = dcCreateSpriteFromSurface;
    dcVtable.deleteSprite = dcDeleteSprite;
    dcVtable.gpuGetBlendFactors = dcGpuGetBlendFactors;
    dcVtable.gpuGetBlendMode = dcGpuGetBlendMode;
    dcVtable.gpuSetBlendMode = dcGpuSetBlendMode;
    dcVtable.gpuSetBlendModeExt = dcGpuSetBlendModeExt;
    dcVtable.gpuSetBlendEnable = dcGpuSetBlendEnable;
    dcVtable.gpuSetAlphaTestEnable = dcGpuSetAlphaTestEnable;
    dcVtable.gpuGetAlphaTestEnable = dcGpuGetAlphaTestEnable;
    dcVtable.gpuSetAlphaTestRef = dcGpuSetAlphaTestRef;
    dcVtable.gpuSetColorWriteEnable = dcGpuSetColorWriteEnable;
    dcVtable.gpuGetColorWriteEnable = dcGpuGetColorWriteEnable;
    dcVtable.gpuGetBlendEnable = dcGpuGetBlendEnable;
    dcVtable.gpuSetTexFilter = dcGpuSetTexFilter;
    dcVtable.gpuSetFog = dcGpuSetFog;
    dcVtable.drawTile = dcDrawTile;
    dcVtable.drawSpriteTiled = dcDrawSpriteTiled;
    dcVtable.createSurface = dcCreateSurface;
    dcVtable.surfaceExists = dcSurfaceExists;
    dcVtable.setRenderTarget = dcSetRenderTarget;
    dcVtable.ensureApplicationSurface = dcEnsureApplicationSurface;
    dcVtable.getSurfaceWidth = dcGetSurfaceWidth;
    dcVtable.getSurfaceHeight = dcGetSurfaceHeight;
    dcVtable.drawSurface = dcDrawSurface;
    dcVtable.drawSurfaceColor = dcDrawSurfaceColor;
    dcVtable.drawSurfaceTiled = dcDrawSurfaceTiled;
    dcVtable.surfaceResize = dcSurfaceResize;
    dcVtable.surfaceFree = dcSurfaceFree;
    dcVtable.surfaceCopy = dcSurfaceCopy;
    dcVtable.surfaceGetPixels = dcSurfaceGetPixels;
    dcVtable.drawTiledPart = dcDrawTiledPart;
    dcVtable.gpuSetShader = dcGpuSetShader;
    dcVtable.gpuResetShader = dcGpuResetShader;
    dcVtable.shaderGetUniform = dcShaderGetUniform;
    dcVtable.shaderGetSamplerIndex = dcShaderGetSamplerIndex;
    dcVtable.shaderSetUniformF = dcShaderSetUniformF;
    dcVtable.shaderSetUniformFArray = dcShaderSetUniformFArray;
    dcVtable.shaderSetUniformI = dcShaderSetUniformI;
    dcVtable.spriteGetTexture = dcSpriteGetTexture;
    dcVtable.surfaceGetTexture = dcSurfaceGetTexture;
    dcVtable.textureGetTexelWidth = dcTextureGetTexelWidth;
    dcVtable.textureGetTexelHeight = dcTextureGetTexelHeight;
    dcVtable.textureGetUVs = dcTextureGetUVs;
    dcVtable.textureSetStage = dcTextureSetStage;
    dcVtable.shaderIsCompiled = dcShaderIsCompiled;
    dcVtable.shadersSupported = dcShadersSupported;
    dcVtable.setMatrix = dcSetMatrix;
    dc->base.drawColor = 0xFFFFFF;
    dc->base.drawAlpha = 1.0f;
    dc->base.drawFont = -1;
    dc->base.drawHalign = 0;
    dc->base.drawValign = 0;
    dc->base.circlePrecision = 24;
    dc->base.currentShader = -1;
    Matrix4f_identity(&dc->base.gmlMatrices[MATRIX_WORLD]);
    dc->blendEnable = true;
    dc->blendMode = bm_normal;
    dc->blendFactors.src = bm_src_alpha;
    dc->blendFactors.dst = bm_inv_src_alpha;
    dc->blendFactors.srcAlpha = bm_src_alpha;
    dc->blendFactors.dstAlpha = bm_inv_src_alpha;
    dc->alphaTestEnable = false;
    dc->alphaTestRef = 0;
    dc->colorWriteR = dc->colorWriteG = dc->colorWriteB = dc->colorWriteA = true;
    dc->fogEnable = false;
    dc->fogColor = 0;
    dc->base.currentShader = -1;
    dc->scaleX = 1.0f;
    dc->scaleY = 1.0f;
    return (Renderer *)dc;
}