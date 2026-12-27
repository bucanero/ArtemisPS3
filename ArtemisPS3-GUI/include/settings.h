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
 * On/off options are 0 for off and 1 for on.  An option added later that is
 * on by default needs care: it reads as 0 (off) in older saves.
 */
#define ARTEMIS_SETTINGS_MAGIC      "ARTS"
#define ARTEMIS_SETTINGS_VERSION    1

typedef struct
{
    char     magic[4];          // ARTEMIS_SETTINGS_MAGIC
    uint16_t version;           // ARTEMIS_SETTINGS_VERSION
    uint16_t size;              // sizeof(artemis_settings_t)
    uint8_t  music;             // 0 off, 1 on (all of these)
    uint8_t  sort;
    uint8_t  animations;
    uint8_t  update_check;
    uint8_t  plugin;            // use the Artemis plugin (off: cheats run by webMAN MOD)
    uint8_t  legacy_keys;       // hold START/SELECT in game to attach/detach
    uint8_t  start_msg;         // the plugin's notification when a game starts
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
