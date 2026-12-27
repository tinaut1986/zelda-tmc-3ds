/* The thread that reads the save states' list and pictures from the SD card, so that neither
 * the game nor the bottom screen waits for it. What it reads: SaveState_ReaderWork in
 * save_state_3ds.c, which cannot include <3ds.h>. */
#include <3ds.h>

#include "save_state_3ds.h"

static Thread sThread;
static LightEvent sWake;
static volatile bool sStop;

bool SaveStateReader_Stopping(void) {
    return sStop;
}

static void ReaderMain(void* arg) {
    (void)arg;
    while (!sStop) {
        LightEvent_Wait(&sWake);
        if (!sStop) SaveState_ReaderWork();
    }
}

bool SaveStateReader_Start(void) {
    if (sThread) return true;
    LightEvent_Init(&sWake, RESET_ONESHOT);
    sStop = false;
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    priority = priority + 3 <= 0x3F ? priority + 3 : 0x3F; /* below the bottom screen's painter */
    sThread = threadCreate(ReaderMain, NULL, 24 * 1024, priority, 0, false);
    return sThread != NULL;
}

void SaveStateReader_Wake(void) {
    if (sThread) LightEvent_Signal(&sWake);
}

void SaveStateReader_Shutdown(void) {
    if (!sThread) return;
    sStop = true;
    LightEvent_Signal(&sWake);
    if (threadJoin(sThread, 2000000000ull) != 0) return; /* stuck on the card: left alone */
    threadFree(sThread);
    sThread = NULL;
}
