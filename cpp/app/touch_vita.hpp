// PS Vita: the rear or the front touch panel as the buttons the Vita lacks (L2, R2, L3, R3), as in
// the GTA SA / re3 Vita ports. The panel is cut into four: top left L2, top right R2, bottom left
// L3, bottom right R3. The Touch panel option picks the panel or turns it off.
#pragma once

namespace app {

void register_touch_option();  // the Controls section; Vita only
bool touch_buttons_on();       // a panel is chosen: L2 / R2 / L3 / R3 exist (hints)
// Reads the chosen panel and reports the zones touched and let go as pad inputs.
void touch_poll(void (*event)(void*, int, bool), void* user);

}  // namespace app
