/* ach_launcher.c - Achievements in RecompLauncher (see ach_launcher.h) */
#include <stdlib.h>

#include "ach_launcher.h"
#include "port_version.h"
#include "rl_achievements.h"

static int casual;          /* already told: the launcher keeps it for the whole session */

int ach_link_wanted(void) {
    const char *s = getenv("RL_SESSION");
    return s && *s;
}
void ach_link_start(void) {
    casual = 0;
    rl_ach_set_info("gng-recomp", PORT_VERSION);
    rl_ach_init("", 0, 0);          /* events from our code: it does not read the RAM */
}
void ach_link_event(const char *id) { rl_ach_event(id); }
void ach_link_earlier(const char *id) { rl_ach_event_earlier(id); }
void ach_link_board(int board, int value) { rl_ach_lboard((uint32_t)board, value); }
void ach_link_casual(const char *reason) {
    if (casual) return;
    casual = 1;
    rl_ach_casual(reason);
}
void ach_link_state_loaded(void) { rl_ach_save_loaded(); }
void ach_link_frame(void) { rl_ach_frame(); }
void ach_link_end(void) { rl_ach_shutdown(); }
/* it says so ("quiet") whenever it has achievements on for this player */
int ach_link_active(void) { return rl_ach_connected() && rl_ach_quiet_toasts(); }
