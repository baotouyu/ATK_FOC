#include "selected.h"
void selected_reset(void) {}
void selected_step(LivePllState *state, const ObserverSample *samples, int direction)
{
    live_pll_step(state,samples,direction);
}
