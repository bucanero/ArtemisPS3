#ifndef ARTEMIS_THEME_H
#define ARTEMIS_THEME_H

#include <tiny3d.h>
#include <pngdec/pngdec.h>

/*
 * Themes: each folder in THEMES_PATH is one, named as the folder.  It has .png
 * files that replace the GUI's images of the same name, and an optional
 * theme.ini.  What it doesn't have, or can't be used, stays as in the default
 * look, which is theme 0.
 */
#define THEMES_PATH         ARTEMIS_PATH "THEMES/"      // ARTEMIS_PATH: codes.h
#define THEMES_MAX          64

// The background can be of any size up to this one: it is stretched to the
// screen.  The other images must be as large as the ones they replace.
#define THEME_BG_WIDTH      1920
#define THEME_BG_HEIGHT     1080

extern char *theme_names[]; // "Default" and the folders, by name; ends with NULL
extern u32 text_color;      // 0xRRGGBB00: add the alpha
extern int theme_dark;      // light text, for a dark background

// Fills theme_names
void theme_list(void);

// A theme's number to save in the settings, from its name (0: the default
// look), and back.  theme_find() returns 0 for a theme that is no longer there.
u32 theme_id(int theme);
int theme_find(u32 id);

// Uses this theme: reads its theme.ini.  Its images are to be loaded then.
void theme_select(int theme);

// Loads the selected theme's image that replaces name, a .png file in memory.  Returns
// 1, or 0 if there is none to use: out is left unchanged then.
int theme_load_image(const char *name, const void *png, u32 png_size, int any_size, pngData *out);

// Makes a dark image light, and the other way around
void theme_invert_image(pngData *image);

#endif
