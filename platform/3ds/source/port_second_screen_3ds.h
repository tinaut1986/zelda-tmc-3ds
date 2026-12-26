#ifndef TMC_PORT_SECOND_SCREEN_3DS_H
#define TMC_PORT_SECOND_SCREEN_3DS_H

#include <stdint.h>
#include <stdbool.h>

#include "bottom_frame_state_3ds.h"
#include "port_second_screen_state.h"

#ifdef __cplusplus
extern "C" {
#endif

bool Port_SecondScreen_3DS_UpdateOpen(void);

uint32_t Port_SecondScreen_3DS_PaintInto(uint32_t* pixels, int width, int height, int strideInPixels,
                                        const SecondScreenSnapshot* snap, uint32_t tick);
void Port_SecondScreen_3DS_ResetFrameState(void);
uint32_t Port_SecondScreen_3DS_RequestRefresh(void);
void Port_SecondScreen_3DS_MarkSubmitted(uint32_t generation, int inGame);
void Port_SecondScreen_3DS_PromoteSubmitted(void);
void Port_SecondScreen_3DS_GetFrameStats(BottomFrameState3DSStats* out);
void Port_SecondScreen_3DS_OnTap(int x, int y, int longPress);
void Port_SecondScreen_3DS_StepTab(int step); /* ZL and ZR as the tabs' buttons: -1 or 1 */
int Port_SecondScreen_3DS_NeedsRefresh(void);
/* The charging battery's animation (bottom_compact_3ds.inc): a step is due; paint it over a copy of the shown picture. */
int Port_SecondScreen_3DS_ChargeLightsDue(void);
void Port_SecondScreen_3DS_PaintBattery(uint32_t* pixels, int width, int height, int strideInPixels);
/* `tick` is the free-running animation tick, `paintedTick` the tick the last
 * scheduled paint used; both are required for the MAP-tab skip signature. */
int Port_SecondScreen_3DS_NeedsPeriodicRefresh(const SecondScreenSnapshot* snap, uint32_t tick,
                                               uint32_t paintedTick, int32_t width,
                                               int32_t height);
void Port_SecondScreen_3DS_ServicePendingTap(void);
void Port_SecondScreen_3DS_OnTouchMove(int x, int y);
void Port_SecondScreen_3DS_OnTouchRelease(void);
/* Feed the held finger every frame so the COLOURS +/- buttons repeat. `nowMs`
 * is a free-running millisecond clock; returns 1 when a step was dispatched. */
int Port_SecondScreen_3DS_OnTouchHold(int x, int y, uint32_t nowMs);
/* The bottom screen shows generation (from RequestRefresh) or a newer paint. */
int Port_SecondScreen_3DS_IsShown(uint32_t generation);
int Port_SecondScreen_3DS_HudChanged(const SecondScreenSnapshot* previous, const SecondScreenSnapshot* current);
int Port_SecondScreen_3DS_SnapshotChangeNeedsRefresh(const SecondScreenSnapshot* previous,
                                                     const SecondScreenSnapshot* current,
                                                     int previousValid);

#ifdef __cplusplus
}
#endif

#endif
