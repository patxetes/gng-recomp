#ifndef GNG_ACH_LAUNCHER_H
#define GNG_ACH_LAUNCHER_H

/* Achievements in RecompLauncher (third_party/recomp-achievements). With
   make RECOMP_ACH=0, or outside the launcher, nothing here does anything.
   The launcher keeps each achievement as Ranked or Casual. Its rules, and ours:
     - what is done live is sent as an event, every session, even if we already had it:
       that is how a Casual one moves up to Ranked;
     - what was got before (without the launcher too) is sent as "earlier": Casual;
     - bootlegs and the prototype are left out: nothing of them is sent;
     - with cheats or a loaded state, the whole session is Casual from then on. */

enum { BOARD_SCORE = 1, BOARD_TIME = 2 };   /* numbers in the list of the website */

#ifdef GNG_RECOMP_ACH
int ach_link_wanted(void);              /* 1: the launcher has opened a session for us */
void ach_link_start(void);
void ach_link_event(const char *id);
void ach_link_earlier(const char *id);
void ach_link_board(int board, int value);
void ach_link_casual(const char *reason);
void ach_link_state_loaded(void);
void ach_link_frame(void);
void ach_link_end(void);
int ach_link_active(void);              /* 1: the launcher is showing the achievements itself */
#else
static inline int ach_link_wanted(void) { return 0; }
static inline void ach_link_start(void) {}
static inline void ach_link_event(const char *id) { (void)id; }
static inline void ach_link_earlier(const char *id) { (void)id; }
static inline void ach_link_board(int board, int value) { (void)board; (void)value; }
static inline void ach_link_casual(const char *reason) { (void)reason; }
static inline void ach_link_state_loaded(void) {}
static inline void ach_link_frame(void) {}
static inline void ach_link_end(void) {}
static inline int ach_link_active(void) { return 0; }
#endif

#endif
