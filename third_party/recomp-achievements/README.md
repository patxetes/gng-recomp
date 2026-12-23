# Recomp Achievements

The [library](https://github.com/elripalda/RecompAchievements) that tells RecompLauncher about
achievements, used by `src/ach_launcher.c`. Only built with `make RECOMP_ACH=1`.

| | |
|---|---|
| Taken from | https://github.com/elripalda/RecompAchievements, commit `493eca89f4951a6055008bcdba83e00ed39aeae5` (22 Dec 2026), folder `sdk/` |
| License | `LICENSE`. Its section 2 allows using it under the GPL in GPL games, as here |
| Includes | rcheevos (`rcheevos/`, MIT) and cJSON (`cjson/`, MIT) |
| Changes | None. The RetroAchievements part, the bridges and the tests are left out |

Outside RecompLauncher it does nothing. To update it, copy the same files from a newer commit and
change the table above.
