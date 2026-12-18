// Which paSCALE this program is built for. The sketch, the simulator and the web demo all include it.
//   paSCALE Nadir   - LilyGo T-Display-S3 AMOLED, 536x240, buttons or touch keys under the front panel
//   paSCALE Horizon - LilyGo T-Display-S3-Long, 640x180, touch on the screen and no buttons at all
// Horizon is picked with -DPASCALE_HORIZON (just build-horizon, just sim-horizon).
#pragma once

#ifdef PASCALE_HORIZON
#define MODEL_NAME "horizon"
#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 180
#else
#define MODEL_NAME "nadir"
#define SCREEN_WIDTH 536
#define SCREEN_HEIGHT 240
#endif

// A measure that is different on each screen: UI_AT(what Nadir uses, what Horizon uses)
#ifdef PASCALE_HORIZON
#define UI_AT(nadir, horizon) (horizon)
#else
#define UI_AT(nadir, horizon) (nadir)
#endif
