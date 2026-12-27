#ifndef ARTEMIS_SETTINGS_H
#define ARTEMIS_SETTINGS_H

#include <stdint.h>

/*
 * The GUI's settings, kept as PS3 save data of the current user
 * (/dev_hdd0/home/<user>/savedata/ARTPS3001-SETTINGS), so each user has
 * their own.  Stored as this struct, as is: a new setting takes bytes from
 * reserved[] (zero in older saves), anything else that changes the layout
 * bumps ARTEMIS_SETTINGS_VERSION (older saves are then ignored).
 *
 * Values are the option values of the Options menu: for on/off options
 * 0 means on.  Except legacy_keys, which is off by default: older saves
 * have 0 there.  And theme, a number made from its name (theme.h).
 */
#define ARTEMIS_SETTINGS_MAGIC      "ARTS"
#define ARTEMIS_SETTINGS_VERSION    1

typedef struct
{
    char     magic[4];          // ARTEMIS_SETTINGS_MAGIC
    uint16_t version;           // ARTEMIS_SETTINGS_VERSION
    uint16_t size;              // sizeof(artemis_settings_t)
    uint8_t  music;             // 0 on, 1 off
    uint8_t  sort;              // 0 on, 1 off
    uint8_t  animations;        // 0 on, 1 off
    uint8_t  update_check;      // 0 on, 1 off
    uint8_t  plugin_off;        // 0: use the Artemis plugin, 1: don't (cheats run by webMAN MOD)
    uint8_t  legacy_keys;       // 1: hold START/SELECT in game to attach/detach, 0: off (note: not 0 = on)
    uint8_t  silent;            // the plugin's notification when a game starts: 0 on, 1 off
    uint8_t  reserved[1];
    uint32_t theme;             // theme_id(), 0: the default look
    uint8_t  reserved2[12];
} artemis_settings_t;

// Reads the current user's settings into s.  Returns 0, or -1 if there are
// none (first run) or they can't be used: s is left unchanged then.
int settings_load(artemis_settings_t *s);

// Writes s as the current user's settings, in the background: returns 0 if
// the save was started.  settings_wait() waits for it to finish.
int settings_save(const artemis_settings_t *s);
void settings_wait(void);

#endif
