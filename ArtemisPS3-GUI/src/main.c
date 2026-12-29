/* 
    Artemis PS3 main.c
*/

#include <ppu-lv2.h>
#include <sys/spu.h>
#include <lv2/spu.h>

#include <stdio.h>
#include <malloc.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <math.h>
#include <assert.h>
#include <sysutil/video.h>
#include <lv2/process.h>
#include <time.h>
#include <dirent.h>
#include <ctype.h>

#include <net/net.h>
#include <net/netctl.h>
#include <net/socket.h>
#include <errno.h>

#include <zlib.h>
#include <io/pad.h>
#include <sys/file.h>

#include <sysmodule/sysmodule.h>
#include <pngdec/pngdec.h>

#include <tiny3d.h>
#include <ps3mapi.h>
#include "libfont.h"

#include "common.h"
#include "codes.h"

#define SC_SYS_POWER        (379)
#define SYS_REBOOT          0x8201
#define SC_FS_MOUNT         (837)

//Menus
#include "menu.h"
#include "menu_about.h"
#include "menu_options.h"
#include "menu_cheats.h"
#include "settings.h"
#include "theme.h"

//Font
#include "comfortaa_bold_ttf.h"
#include "comfortaa_light_ttf.h"
#include "comfortaa_regular_ttf.h"

//Sound
#include <soundlib/spu_soundlib.h>
#include <soundlib/audioplayer.h>
#include "spu_soundmodule_bin.h"
#include "background_music_mp3.h"

// SPU
u32 inited;
u32 spu = 0;
sysSpuImage spu_image;

#define INITED_CALLBACK     1
#define INITED_SPU          2
#define INITED_SOUNDLIB     4
#define INITED_AUDIOPLAYER  8

#define SPU_SIZE(x) (((x)+127) & ~127)

#define load_menu_texture(name, type) \
    ({ extern const uint8_t name##_##type []; \
       extern const uint32_t name##_##type##_size; \
       menu_textures[name##_##type##_index].buffer = (const void*) name##_##type; \
       menu_textures[name##_##type##_index].size = name##_##type##_size; \
       menu_textures[name##_##type##_index].file = #name; \
    })

#define ANALOG_CENTER       0x78
#define ANALOG_THRESHOLD    0x68
#define ANALOG_MIN          (ANALOG_CENTER - ANALOG_THRESHOLD)
#define ANALOG_MAX          (ANALOG_CENTER + ANALOG_THRESHOLD)

//Pad stuff
padInfo padinfo;
padData paddata[MAX_PADS];
padData padA[MAX_PADS];
padData padB[MAX_PADS];

//Options

void music_callback(int index, int sel);
void sort_callback(int index, int sel);
void ani_callback(int index, int sel);
void theme_callback(int index, int sel);
void update_callback(int index, int sel);
void plugin_callback(int index, int sel);
void legacy_callback(int index, int sel);
void startmsg_callback(int index, int sel);
void vercheck_callback(int index, int sel);
void clearcache_callback(int index, int sel);

// Sony's button glyphs (UTF-8 of private-use characters), drawn by system dialogs
#define GLYPH_PS            "\xEF\xA2\x92"
#define GLYPH_L1            "\xEF\xA2\x88"
#define GLYPH_R1            "\xEF\xA2\x8B"
#define GLYPH_SELECT        "\xEF\xA2\x8E"
#define GLYPH_START         "\xEF\xA2\x8F"

// The Artemis plugin (ArtemisPS3-PRX, with the in-game menu) is loaded from
// ARTEMIS_PATH "artemis_ps3.sprx".  Turned off, the cheats are left to another
// tool (webMAN MOD), which reads art.txt itself.
#define USE_PLUGIN()        (menu_options_selections[OPT_PLUGIN])      // on/off options: 0 off, 1 on

// The plugin's settings, a "name=0" or "name=1" line for each:
//  hotkeys: it attaches when START is held in game, and detaches when SELECT
//           is held (as the original plugin did)
//  silent:  no notification when a game starts (the opposite of the menu's
//           In-Game Start Notification)
// Written on Start and when leaving the Options menu; without it they are 0.
#define PLUGIN_CONFIG_PATH  ARTEMIS_PATH "plugin.cfg"
#define USE_LEGACY_KEYS()   (USE_PLUGIN() && menu_options_selections[OPT_LEGACY_KEYS])

// Indexes in menu_options_options (the order of the Options menu)
enum {
    OPT_MUSIC, OPT_ANIMATIONS, OPT_THEME, OPT_SORT, OPT_UPDATE_CHECK, OPT_UPDATE_CHEATS, OPT_CLEAR_CACHE,
    OPT_PLUGIN, OPT_START_MSG, OPT_LEGACY_KEYS,
};

const option menu_options_options[] = {
	{ .name = "Background Music", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = music_callback, .group = "App" },
	{ .name = "Menu Animations", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = ani_callback },
	{ .name = "Theme", .options = theme_names, .type = ARTEMIS_OPTION_LIST, .callback = theme_callback },
	{ .name = "Sort Cheats", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = sort_callback },
	{ .name = "Version Update Check", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = vercheck_callback },
	{ .name = "Update Local Cheats", .options = NULL, .type = ARTEMIS_OPTION_CALL, .callback = update_callback },
	{ .name = "Clear Local Cache", .options = NULL, .type = ARTEMIS_OPTION_CALL, .callback = clearcache_callback },
	{ .name = "Use Artemis Cheat Plugin", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = plugin_callback, .group = "Plugin" },
	{ .name = "In-Game Start Notification", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = startmsg_callback, .needs = OPT_PLUGIN },
	{ .name = "Enable Legacy Hotkeys (START / SELECT)", .options = NULL, .type = ARTEMIS_OPTION_BOOL, .callback = legacy_callback, .needs = OPT_PLUGIN },
	{ .name = NULL }
};

int doSort = 1;
int doAni = 1;

int menu_options_maxopt = 0;
int * menu_options_maxsel;
int * menu_options_selections;

const char * VERSION = "r7";                //Artemis PS3 version (about menu)
const int MENU_TITLE_OFF = 30;              //Offset of menu title text from menu mini icon
const int MENU_ICON_OFF = 70;               //X Offset to start printing menu mini icon
const int MENU_ANI_MAX = 0x80;              //Max animation number
const int MENU_MAIN_ICON_WIDTH = 80;		//Width of main menu icons
const int MENU_SPLIT_OFF = 200;				//Offset from left of sub/split menu to start drawing

int close_art = 0;

png_texture * menu_textures;           // png_texture array for main menu, initialized in LoadTexture
const int menu_size = 34;              // Size of menu png_texture array

u32 * texture_mem;                          // Pointers to texture memory
u32 * font_mem;                             // Pointer after font

int screen_width = 0, screen_height = 0;    // Set to dimensions of the screen in main()

int highlight_alpha = 128;                  // Alpha of the selected
int highlight_pulse = 1;                    // Whether the increment the highlight
int highlight_amount = 6;                   // Amount of alpha to inc/dec each time
int pause_pulse = 0;                        // Counter that holds how long alpha is held in place
int idle_time = 0;                          // Set by readPad

const char * menu_main_description = "PlayStation 3 Hacking System";

const char * menu_about_strings[] = { "Berion", "Designer",
									"NzV", "PS3MAPI",
									"Dnawrkshp", "Programmer",
									"Bucanero", "Network / Plugins",
									NULL, NULL };

const char * menu_about_strings_project[] = { "Lazy Bastard", "Project Founder",
											"PS2Dragon", "Artemis Logo",
											NULL, NULL };

//Artemis plugin
#define ARTEMIS_PLUGIN_ERROR       -1
#define ARTEMIS_PLUGIN_NOT_LOADED   0
#define ARTEMIS_PLUGIN_LOADED       1
#define ARTEMIS_PLUGIN_SLOT         5

//Game filtering
#define GAMES_MOUNT_PATH		"/dev_hdd0/GAMES/"
#define GAMES_PSN_PATH			"/dev_hdd0/game/"
#define GAMES_DISC_PATH			"/app_home/PS3_GAME/PARAM.SFO"
#define GAMES_BDVD_PATH			"/dev_bdvd/PS3_GAME/PARAM.SFO"

char * * user_installed_titleids;
int user_installed_titleids_count = 0;

/*
* 0 - Main Menu
* 1 - Code Menu (User List)
* 2 - Code Menu (Online List)
* 3 - About Menu
* 4 - Options Menu
* 5 - Code Menu (Select Cheats)
* 6 - Code Menu (View Cheat)
* 7 - Code Menu (View Cheat Options)
*/
int menu_id = 0;																					// Menu currently in
int menu_sel = 0;																					// Index of selected item (use varies per menu)
int menu_old_sel[] = { 0, 0, 0, 0, 0, 0, 0, 0 };													// Previous menu_sel for each menu
int last_menu_id[] = { 0, 0, 0, 0, 0, 0, 0, 0 };													// Last menu id called (for returning)
const char * menu_pad_help[] = { NULL,																//Main
								"\x10 Select    \x13 Back    \x12 Filter    \x11 Refresh",			//User list   
								"\x10 Select    \x13 Back    \x12 Filter    \x11 Refresh",			//Online list
								"\x13 Back",														//About
								"\x10 Select    \x13 Back",											//Options
								"\x10 Enable    \x11 Toggle Mode    \x12 Edit Code    \x13 Back",	//Select Cheats
								"\x10 Edit Line    \x12 Rename    \x13 Back",									//View Cheat
								"\x10 Select    \x13 Back"											//Cheat Option
								};

/*
* User code list
*/
struct game_entry * user_game_list = NULL;
int user_game_count = 0;

/*
* Online code list
*/
struct game_entry * online_game_list = NULL;
int online_game_count = 0;

/*
* Filtered code list
*/
int filter_user_count = 0;
int filter_online_count = 0;

struct game_entry selected_entry;
struct code_entry selected_centry;
int option_index = 0;

// Set to dimensions of the screen in main()
int screen_width;
int screen_height;

void release_all(void) {
    
    if(inited & INITED_CALLBACK)
        sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);

    if(inited & INITED_AUDIOPLAYER)
        StopAudio();
    
    if(inited & INITED_SOUNDLIB)
        SND_End();

    if(inited & INITED_SPU) {
        sysSpuRawDestroy(spu);
        sysSpuImageClose(&spu_image);
    }

    inited=0;
    
}

static void sys_callback(uint64_t status, uint64_t param, void* userdata) {

     switch (status) {
        case SYSUTIL_EXIT_GAME: //0x0101
            release_all();
            sysProcessExit(1);
            break;
      
		case SYSUTIL_MENU_OPEN: //0x0131

			break;
		case SYSUTIL_MENU_CLOSE: //0x0132

			break;
       default:
           break;
         
    }
}

char ** LoadGames_ReadDirectory(char * path, const char * param, int * ret_count)
{
	DIR *d;
	struct dirent *dir;

	char fullPath[1024];

	char * * files = (char**)malloc(1000 * sizeof(char*));

	int count = 0;

	if ((d = opendir(path)))
	{
		while ((dir = readdir(d)) != NULL && count < 1000)
		{
			if (strcmp(dir->d_name, ".") != 0 && strcmp(dir->d_name, "..") != 0)
			{
				snprintf(fullPath, sizeof(fullPath)-1, "%s%s%s", path, dir->d_name, param);
				if (file_exists(fullPath) == SUCCESS)
				{
					files[count] = (char*)malloc(strlen(fullPath) + 1);
					strcpy(files[count], (char*)fullPath);
					count++;
				}
			}
		}
		closedir(d);
	}

	*ret_count = count;
	return files;
}

void LoadGames(void)
{
	int id_count[4];
	char ** id_path[4];
	int count = 0, x = 0, y = 0;

	init_loading_screen("Scanning installed games...");

	//Free old array if exists
	if (user_installed_titleids)
	{
		for (x = 0; x < user_installed_titleids_count; x++)
			if (user_installed_titleids[x])
				free(user_installed_titleids);

		free(user_installed_titleids);
	}
	user_installed_titleids_count = 0;
	
	id_path[0] = LoadGames_ReadDirectory(GAMES_MOUNT_PATH, "/PS3_GAME/PARAM.SFO", &id_count[0]);
	id_path[1] = LoadGames_ReadDirectory(GAMES_PSN_PATH, "/PARAM.SFO", &id_count[1]);
	id_path[2] = (char **)malloc(1 * sizeof(char*));
	if (file_exists(GAMES_DISC_PATH) == SUCCESS)
	{
		asprintf(&id_path[2][0], GAMES_DISC_PATH);
		id_count[2] = 1;
	}
	else
	{
		id_count[2] = 0;
		id_path[2][0] = NULL;
	}
	id_path[3] = (char **)malloc(1 * sizeof(char*));
	if (file_exists(GAMES_BDVD_PATH) == SUCCESS)
	{
		asprintf(&id_path[3][0], GAMES_BDVD_PATH);
		id_count[3] = 1;
	}
	else
	{
		id_count[3] = 0;
		id_path[3][0] = NULL;
	}

	count = id_count[0] + id_count[1] + id_count[2];
	if (count > 0)
	{
		user_installed_titleids = (char **)malloc(count * sizeof(char*));
		for (x = 0; x < 3; x++)
		{
			if (id_path[x])
			{
				for (y = 0; y < id_count[x]; y++)
				{
					if (id_path[x][y])
					{
						user_installed_titleids[user_installed_titleids_count] = (char*)malloc(10);

						int fSize = getFileSize(id_path[x][y]);
						char * fullFile = readFile(id_path[x][y]);
						strncpy((char*)user_installed_titleids[user_installed_titleids_count], (char*)&fullFile[fSize - 0x18], 10);
						free(fullFile);
						fullFile = NULL;

						LOG("Read %s -> (%s)", id_path[x][y], user_installed_titleids[user_installed_titleids_count]);
						if (strlen(user_installed_titleids[user_installed_titleids_count]) == 9)
							user_installed_titleids_count++;
						else
							free(user_installed_titleids[user_installed_titleids_count]);

						free(id_path[x][y]);
					}
				}
				free(id_path[x]);
			}
		}
	}
	LOG("Detected %d titles", user_installed_titleids_count);

	stop_loading_screen();
}

/*
 * Editing a line or the name in the Cheat View.
 */

// Adds a list, not read yet, at position pos of the user or online list.  The
// array is longer than its count while it's filtered.
static int InsertGame(struct game_entry ** list, int * count, int * filter_count, int pos, const char * path)
{
    int total = *filter_count ? *filter_count : *count;
    struct game_entry * grown = (struct game_entry *)realloc(*list, sizeof(struct game_entry) * (total + 1));

    if (!grown)
        return 0;
    *list = grown;
    memmove(&grown[pos + 1], &grown[pos], sizeof(struct game_entry) * (total - pos));
    memset(&grown[pos], 0, sizeof(struct game_entry));
    SetGamePath(&grown[pos], path);
    (*count)++;
    if (*filter_count)
        (*filter_count)++;
    return 1;
}

// The first edit of a list made a copy (dest).  The game on the screen, with
// its enabled cheats, is now that copy; the original is listed before it.
static void SwitchToEditedList(int menu, const char * dest)
{
    struct game_entry ** list = (menu == 2) ? &online_game_list : &user_game_list;
    int * count = (menu == 2) ? &online_game_count : &user_game_count;
    int * filter_count = (menu == 2) ? &filter_online_count : &filter_user_count;
    int sel = menu_old_sel[menu], i;

    if (InsertGame(list, count, filter_count, sel, (*list)[sel].path))
        sel++;
    SetGamePath(&(*list)[sel], dest);
    selected_entry = (*list)[sel];
    menu_old_sel[menu] = sel;

    // from the online list: it's a new local file
    if (menu == 2 && user_game_list)
    {
        for (i = 0; i < user_game_count && strcasecmp(user_game_list[i].name, selected_entry.name) <= 0; i++)
            ;
        InsertGame(&user_game_list, &user_game_count, &filter_user_count, i, dest);
    }
    WriteCheatsIndex();         // for the plugin
}

// The files a change reads (path) and writes (dest), 256 bytes each.  Returns
// 0, after telling why, if the list can't be changed.
static int GetEditPaths(char * path, char * dest)
{
    // a list from the online cache has only its file name
    snprintf(path, 256, "%s%s", selected_entry.path[0] == '/' ? "" : ONLINE_LOCAL_CACHE, selected_entry.path);
    if (isOwnList(path))
    {
        snprintf(dest, 256, "%s", path);
        return 1;
    }
    EditedListPath(path, dest, 256);
    if (strlen(dest) >= 256 - 5)
    {
        show_dialog(0, "This cheat list can't be edited: its name is too long.");
        return 0;
    }
    if (file_exists(dest) == SUCCESS)
    {
        show_dialog(0, "You already have an edited copy of this cheat list.\n\nMake your changes there: it's in Cheats, with \"(edited)\" in its name.");
        return 0;
    }
    return 1;
}

// After trying to save a change
static void EndEdit(int saved, const char * path, const char * dest)
{
    if (!saved)
    {
        show_dialog(0, "The change couldn't be saved.");
        return;
    }
    if (strcmp(path, dest) != 0)
        SwitchToEditedList(last_menu_id[5], dest);          // the user or the online list
    selected_centry = selected_entry.codes[menu_old_sel[5]];
}

static void RenameCode(void)
{
    struct code_entry * code = &selected_entry.codes[menu_old_sel[5]];
    char text[OSK_TEXT_MAX], path[256], dest[256];
    char * name = text, * c;
    int ret;

    if (!code->name || strlen(code->name) >= sizeof(text))
    {
        show_dialog(0, "This cheat can't be renamed: its name is missing or too long.");
        return;
    }
    if (!GetEditPaths(path, dest))
        return;

    strcpy(text, code->name);
    ret = osk_edit_text("Name of the cheat", text, sizeof(text), 1);
    if (ret == OSK_TEXT_CANCELED)
        return;

    for (c = text + strlen(text); c > text && c[-1] == ' '; c--)
        c[-1] = 0;
    while (*name == ' ')
        name++;
    if (ret == OSK_TEXT_OK && strcmp(name, code->name) == 0)
        return;
    if (ret != OSK_TEXT_OK || !isCodeNameValid(name))
    {
        show_dialog(0, "That name can't be used, so nothing was changed.\n\nIt can't be empty, or have the characters # { }");
        return;
    }
    EndEdit(SaveCodeName(path, dest, code, name), path, dest);
}

static void EditCodeLine(int line)
{
    struct code_entry * code = &selected_entry.codes[menu_old_sel[5]];
    char old[OSK_TEXT_MAX], text[OSK_TEXT_MAX], path[256], dest[256];
    char * c;
    int ret;

    if (!GetCodeLine(code->codes, line, old, sizeof(old)) || !isCodeLineEditable(old))
    {
        show_dialog(0, "This line can't be edited.\n\nOnly code lines can: type, address and value, up to 511 characters.");
        return;
    }

    if (!GetEditPaths(path, dest))
        return;

    strcpy(text, old);
    ret = osk_edit_text("Edit the code line (hexadecimal)", text, sizeof(text), 0);
    if (ret == OSK_TEXT_CANCELED)
        return;

    // no spaces at the end, and hex digits in capitals (Z marks an option)
    for (c = text + strlen(text); c > text && c[-1] == ' '; c--)
        c[-1] = 0;
    if (text[0] != '1')
        for (c = text; *c; c++)
            *c = toupper((unsigned char)*c);
    if (ret == OSK_TEXT_OK && strcmp(text, old) == 0)
        return;

    if (ret != OSK_TEXT_OK || !isCodeLineEditable(text))
    {
        show_dialog(0, "That isn't a valid code line, so nothing was changed.\n\nIt needs a type, an address and a value, with a space between them.");
        return;
    }
    if (!isValueLengthEqual(old, text) &&
        !show_dialog(1, "The new value has a different length, so the cheat will write a different number of bytes.\n\nSave it anyway?"))
        return;

    EndEdit(SaveCodeLine(path, dest, code, line, text), path, dest);
}

/*
 * Settings: the Options menu's values (menu_options_selections), saved as
 * the current user's PS3 save data (settings.c).  On/off options: 0 off, 1 on.
 */
static void LoadOptions(void)
{
    artemis_settings_t s;

    // the defaults; all others are 0
    menu_options_selections[OPT_MUSIC] = 1;
    menu_options_selections[OPT_ANIMATIONS] = 1;
    menu_options_selections[OPT_SORT] = 1;
    menu_options_selections[OPT_UPDATE_CHECK] = 1;
    menu_options_selections[OPT_PLUGIN] = 1;
    menu_options_selections[OPT_START_MSG] = 1;

    if (settings_load(&s) != 0)
        return;                     // first run: keep the defaults

    menu_options_selections[OPT_MUSIC] = s.music ? 1 : 0;
    menu_options_selections[OPT_SORT] = s.sort ? 1 : 0;
    menu_options_selections[OPT_ANIMATIONS] = s.animations ? 1 : 0;
    menu_options_selections[OPT_THEME] = theme_find(s.theme);
    menu_options_selections[OPT_UPDATE_CHECK] = s.update_check ? 1 : 0;
    menu_options_selections[OPT_PLUGIN] = s.plugin ? 1 : 0;
    menu_options_selections[OPT_LEGACY_KEYS] = s.legacy_keys ? 1 : 0;
    menu_options_selections[OPT_START_MSG] = s.start_msg ? 1 : 0;
    LOG("settings: music %d sort %d ani %d update %d plugin %d legacy keys %d start msg %d",
        s.music, s.sort, s.animations, s.update_check, s.plugin, s.legacy_keys, s.start_msg);
}

static void WritePluginConfig(void)
{
    char cfg[64];
    char *old = readFile(PLUGIN_CONFIG_PATH);
    int log = 0;

    // "log=1" (the plugin's debug log) has no option here, it's set by hand: keep it
    for (char *p = old; p; p = strchr(p, '\n'))
    {
        if (*p == '\n')
            p++;
        if (strncmp(p, "log=", 4) == 0)
            log = (p[4] == '1');
    }
    free(old);

    snprintf(cfg, sizeof(cfg), "hotkeys=%d\nsilent=%d\nlog=%d\n",
        USE_LEGACY_KEYS() ? 1 : 0, !menu_options_selections[OPT_START_MSG], log);
    writeFile(PLUGIN_CONFIG_PATH, cfg, "");
}

static void SaveOptions(void)
{
    artemis_settings_t s;

    memset(&s, 0, sizeof(s));
    s.music = menu_options_selections[OPT_MUSIC];
    s.sort = menu_options_selections[OPT_SORT];
    s.animations = menu_options_selections[OPT_ANIMATIONS];
    s.theme = theme_id(menu_options_selections[OPT_THEME]);
    s.update_check = menu_options_selections[OPT_UPDATE_CHECK];
    s.plugin = menu_options_selections[OPT_PLUGIN];
    s.legacy_keys = menu_options_selections[OPT_LEGACY_KEYS];
    s.start_msg = menu_options_selections[OPT_START_MSG];
    if (settings_save(&s) != 0)
        LOG("settings: can't start saving");
    WritePluginConfig();
}

int isArtemisLoaded(void)
{
    //if user selects wMM skip the plugin check
    if (!USE_PLUGIN())
        return ARTEMIS_PLUGIN_LOADED;

    //Check if COBRA+PS3MAPI is installed
    if (has_cobra_mamba() && has_ps3mapi())
    {
        LOG("COBRA/MAMBA+PS3MAPI Detected\n");
        if (!ps3mapi_get_vsh_plugin_slot_by_name("ART"))
        {
            LOG("COBRA: Artemis is not loaded yet\n");
            return ARTEMIS_PLUGIN_NOT_LOADED;
        }
        else if (ps3mapi_get_vsh_plugin_slot_by_filename(ARTEMIS_PATH "artemis_ps3.sprx") == ARTEMIS_PLUGIN_SLOT)
        {
            LOG("COBRA: Artemis running\n");
            return ARTEMIS_PLUGIN_SLOT;
        }
        else
        {
            LOG("COBRA: Artemis running (external)");
            return ARTEMIS_PLUGIN_LOADED;
        }
    }

    return ARTEMIS_PLUGIN_ERROR;
}

void DeleteBootHistory(void)
{
    DIR *d;
    struct dirent *dir;
    d = opendir("/dev_hdd0/home/");
    char fullPath[256];
    
    //Delete home boot history files first
    while ((dir = readdir(d)) != NULL)
    {
        if (strstr(dir->d_name, ".") == NULL && strstr(dir->d_name, "..") == NULL)
        {
            snprintf(fullPath, sizeof(fullPath)-1, "%s%s%s", "/dev_hdd0/home/", dir->d_name, "/etc/boot_history.dat");
            unlink_secure(fullPath);
        }
    }
    closedir(d);
    
    //Delete the other boot history files
    unlink_secure("/dev_hdd0/vsh/pushlist/game.dat");
    unlink_secure("/dev_hdd0/vsh/pushlist/patch.dat");
}

int pad_time = 0, rest_time = 0, pad_held_time = 0, rest_held_time = 0;
u16 oldPad = 0;

int readPad(int port)
{
    ioPadGetInfo(&padinfo);
    int off = 2;
    int retDPAD = 0, retREST = 0;
    u8 dpad = 0, _dpad = 0;
    u16 rest = 0, _rest = 0;
    
    if(padinfo.status[port])
    {
        ioPadGetData(port, &padA[port]);
        
		if (padA[port].ANA_L_V < ANALOG_MIN)
			padA[port].BTN_UP = 1;
			
		if (padA[port].ANA_L_V > ANALOG_MAX)
			padA[port].BTN_DOWN = 1;
			
		if (padA[port].ANA_L_H < ANALOG_MIN)
			padA[port].BTN_LEFT = 1;
			
		if (padA[port].ANA_L_H > ANALOG_MAX)
			padA[port].BTN_RIGHT = 1;

        //new
        dpad = ((char)*(&padA[port].zeroes + off) << 8) >> 12;
        rest = ((((char)*(&padA[port].zeroes + off) & 0xF) << 8) | ((char)*(&padA[port].zeroes + off + 1) << 0));
        
        //old
        _dpad = ((char)*(&padB[port].zeroes + off) << 8) >> 12;
        _rest = ((((char)*(&padB[port].zeroes + off) & 0xF) << 8) | ((char)*(&padB[port].zeroes + off + 1) << 0));
        
        if (dpad == 0 && rest == 0)
            idle_time++;
        else
            idle_time = 0;
        
        //Copy new to old
        //memcpy(&_paddata[port].zeroes + off, &paddata[port].zeroes + off, size);
        memcpy(paddata, padA, sizeof(padData));
        memcpy(padB, padA, sizeof(padData));
        
        
        //DPad has 3 mode input delay
        if (dpad == _dpad && dpad != 0)
        {
            if (pad_time > 0) //dpad delay
            {
                pad_held_time++;
                pad_time--;
                retDPAD = 0;
            }
            else
            {
                //So the pad speeds up after a certain amount of time being held
                if (pad_held_time > 180)
                {
                    pad_time = 2;
                }
                else if (pad_held_time > 60)
                {
                    pad_time = 5;
                }
                else
                    pad_time = 20;
                
                retDPAD = 1;
            }
        }
        else
        {
            pad_held_time = 0;
            pad_time = 0;
        }
        
        //rest has its own delay
        if (rest == _rest && rest != 0)
        {
            if (rest_time > 0) //rest delay
            {
                rest_held_time++;
                rest_time--;
                retREST = 0;
            }
            else
            {
                //So the pad speeds up after a certain amount of time being held
                if (rest_held_time > 180)
                {
                    rest_time = 2;
                }
                else if (rest_held_time > 60)
                {
                    rest_time = 5;
                }
                else
                    rest_time = 20;
                
                retREST = 1;
            }
        }
        else
        {
            rest_held_time = 0;
            rest_time = 0;
        }
        
    }
    
    if (!retDPAD && !retREST)
        return 0;
    
    if (!retDPAD)
    {
        paddata[port].BTN_LEFT = 0;
        paddata[port].BTN_RIGHT = 0;
        paddata[port].BTN_UP = 0;
        paddata[port].BTN_DOWN = 0;
    }
    
    if (!retREST)
    {
        paddata[port].BTN_L2 = 0;
        paddata[port].BTN_R2 = 0;
        paddata[port].BTN_L1 = 0;
        paddata[port].BTN_R1 = 0;
        paddata[port].BTN_TRIANGLE = 0; 
        paddata[port].BTN_CIRCLE = 0;
        paddata[port].BTN_CROSS = 0;
        paddata[port].BTN_SQUARE = 0;
        paddata[port].BTN_SELECT = 0;
        paddata[port].BTN_L3 = 0;
        paddata[port].BTN_R3 = 0;
        paddata[port].BTN_START = 0;
    }
    
    return 1;
}

void Draw_MainMenu_Ani(void)
{
    int w = 0, h = 0;
    
    int max = MENU_ANI_MAX, ani = 0;
    for (ani = 0; ani < max; ani++)
    {
        tiny3d_Clear(0xff000000, TINY3D_CLEAR_ALL);
        
        tiny3d_AlphaTest(1, 0x10, TINY3D_ALPHA_FUNC_GEQUAL);
        
        tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
            TINY3D_BLEND_FUNC_SRC_ALPHA_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_RGB_ONE_MINUS_SRC_ALPHA,
            TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
        
        tiny3d_Project2D();
        
        DrawBackground2D(theme_dark ? 0x000000FF : 0xFFFFFFFF);
        
        //------------ Backgrounds
        u8 bg_a = (u8)(ani * 2);
        if (bg_a < 0x20)
            bg_a = 0x20;
        int logo_a_t = ((ani < 0x30) ? 0 : ((ani - 0x20)*3));
        if (logo_a_t > 0xFF)
            logo_a_t = 0xFF;
        u8 logo_a = (u8)logo_a_t;
        
        //Background
		DrawBackgroundTexture(0, bg_a);
        
        //Artemis logo
		w = 500, h = 88;
        DrawTexture(menu_textures[titlescr_logo_png_index], 424 - (w / 2), 256 - (h / 2) - 100, 0, w, h, 0xFFFFFF00 | logo_a);
        
		//Artemis description
		SetFontAlign(1);
		SetCurrentFont(font_comfortaa_light);
		SetFontSize(18, 16);
		SetFontColor(text_color | logo_a, 0x00000000);
		DrawString(screen_width / 2, 210, (char*)menu_main_description);
        
        tiny3d_Flip();
    }
    
    max = MENU_ANI_MAX / 2;
    int rate = (0x100 / max);
    for (ani = 0; ani < max; ani++)
    {
        tiny3d_Clear(0xff000000, TINY3D_CLEAR_ALL);
        
        tiny3d_AlphaTest(1, 0x10, TINY3D_ALPHA_FUNC_GEQUAL);
        
        tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
            TINY3D_BLEND_FUNC_SRC_ALPHA_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_RGB_ONE_MINUS_SRC_ALPHA,
            TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
        
        tiny3d_Project2D();
        
        DrawBackground2D(theme_dark ? 0x000000FF : 0xFFFFFFFF);
        
        u8 icon_a = (u8)(((ani * rate) > 32) ? 32 : (ani * rate));
        
        //------------ Backgrounds
        
        //Background
		DrawBackgroundTexture(0, 0xFF);
        
        //Artemis logo
        w = 500; h = 88;
        DrawTexture(menu_textures[titlescr_logo_png_index], 424 - (w / 2), 256 - (h / 2) - 100, 0, w, h, 0xFFFFFFFF);

		//Artemis description
		SetFontAlign(1);
		SetCurrentFont(font_comfortaa_light);
		SetFontSize(18, 16);
		SetFontColor(text_color | 0xFF, 0x00000000);
		DrawString(screen_width / 2, 210, (char*)menu_main_description);

		SetFontSize(12, 12);
		DrawString(screen_width / 2, 480, "www.gamehacking.org/artemis");
        
        //------------ Info
        //c = 11;
        //w = (2 * menu_textures[c].texture.width) / 4; h = (2 * menu_textures[c].texture.height) / 4;
        //DrawTexture(menu_textures[c], 424 - (w / 2), 450, 0, w, h, 0xffffff00 | icon_a);
        
        //------------ Icons
        
        //Start game
		DrawTexture(menu_textures[titlescr_ico_xmb_png_index], 50 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | icon_a);
        
        //Cheats
		DrawTexture(menu_textures[titlescr_ico_cht_png_index], 150 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | icon_a);

        //Online cheats
		DrawTexture(menu_textures[titlescr_ico_net_png_index], 250 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | icon_a);
        
        //Options
		DrawTexture(menu_textures[titlescr_ico_opt_png_index], 350 + 150 + 5, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | icon_a);
        
        //About
		DrawTexture(menu_textures[titlescr_ico_abt_png_index], 450 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | icon_a);
        
        tiny3d_Flip();

		if (icon_a == 32)
			break;
    }
    
    highlight_alpha = 32;
}

void Draw_MainMenu(void)
{
    int c = bgimg_png_index, w = 0, h = 0;
    
    //------------ Backgrounds
    
    //Background
	DrawBackgroundTexture(0, 0xff);
    
    //Artemis logo
    c = titlescr_logo_png_index;
    w = 500; h = 88;
    DrawTexture(menu_textures[c], 424 - (w / 2), 256 - (h / 2) - 100, 0, w, h, 0xffffffff);
    
	//Artemis description
	SetFontAlign(1);
	SetCurrentFont(font_comfortaa_light);
	SetFontSize(18, 16);
	SetFontColor(text_color | 0xFF, 0x00000000);
	DrawString(screen_width / 2, 210, (char*)menu_main_description);

	SetFontSize(12, 12);
	DrawString(screen_width / 2, 480, "www.gamehacking.org/artemis");

    //------------ Info
    //c = 11;
    //w = (2 * menu_textures[c].texture.width) / 4; h = (2 * menu_textures[c].texture.height) / 4;
    //DrawTexture(menu_textures[c], 424 - (w / 2), 450, 0, w, h, 0xffffffff);
    
    //------------ Icons
	SetFontAlign(3);
	SetFontSize(12, 12);
	SetCurrentFont(font_comfortaa_regular);

    //Start game
	c = titlescr_ico_xmb_png_index;
	DrawTexture(menu_textures[c], 50 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | ((menu_sel == 0) ? 0xFF : 32));
	SetFontColor(text_color | ((menu_sel == 0) ? 0xFF : 32), 0x00000000);
	DrawString(50 + 150 + (MENU_MAIN_ICON_WIDTH / 2), 390, "Start game");

    //Cheats
	c = titlescr_ico_cht_png_index;
	DrawTexture(menu_textures[c], 150 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | ((menu_sel == 1) ? 0xFF : 32));
	SetFontColor(text_color | ((menu_sel == 1) ? 0xFF : 32), 0x00000000);
	DrawString(150 + 150 + (MENU_MAIN_ICON_WIDTH / 2) + 5, 390, "Cheats");

    //Online Cheats
	c = titlescr_ico_net_png_index;
	DrawTexture(menu_textures[c], 250 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | ((menu_sel == 2) ? 0xFF : 32));
	SetFontColor(text_color | ((menu_sel == 2) ? 0xFF : 32), 0x00000000);
	DrawString(250 + 150 + (MENU_MAIN_ICON_WIDTH / 2) + 5, 390, "Online DB");

    //Options
	c = titlescr_ico_opt_png_index;
	DrawTexture(menu_textures[c], 350 + 150 + 5, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | ((menu_sel == 3) ? 0xFF : 32));
	SetFontColor(text_color | ((menu_sel == 3) ? 0xFF : 32), 0x00000000);
	DrawString(350 + 150 + (MENU_MAIN_ICON_WIDTH / 2) + 14, 390, "Options");

    //About
	c = titlescr_ico_abt_png_index;
	DrawTexture(menu_textures[c], 450 + 150, 320, 0, MENU_MAIN_ICON_WIDTH, 64, 0xffffff00 | ((menu_sel == 4) ? 0xFF : 32));
	SetFontColor(text_color | ((menu_sel == 4) ? 0xFF : 32), 0x00000000);
	DrawString(450 + 150 + (MENU_MAIN_ICON_WIDTH / 2), 390, "About");

	SetFontAlign(0);
}

#define SONY_FONT(name) "/dev_flash/data/font/SCE-PS3-" name ".TTF"

// Used only in initialization. Allocates 64 mb for textures and loads the font
void LoadTexture(void)
{
    texture_mem = tiny3d_AllocTexture(64*1024*1024); // alloc 64MB of space for textures (this pointer can be global)
    
    u32 * texture_pointer; // use to asign texture space without changes texture_mem

    if(!texture_mem) return; // fail!

    texture_pointer = texture_mem;
    
    ResetFont();
    
	TTFLoadFont(NULL, (void *)comfortaa_regular_ttf, comfortaa_regular_ttf_size);
    texture_pointer = (u32 *) AddFontFromTTF((u8 *) texture_pointer, 32, 255, 32, 32, TTF_to_Bitmap);
	TTFLoadFont(NULL, (void *)comfortaa_bold_ttf, comfortaa_bold_ttf_size);
    texture_pointer = (u32 *) AddFontFromTTF((u8 *) texture_pointer, 32, 255, 32, 32, TTF_to_Bitmap);
	TTFLoadFont(NULL, (void *)comfortaa_light_ttf, comfortaa_light_ttf_size);
    texture_pointer = (u32 *) AddFontFromTTF((u8 *) texture_pointer, 32, 255, 32, 32, TTF_to_Bitmap);
    
    TTFUnloadFont();

    // Characters the menu font doesn't have. The Chinese font has the Japanese ones
    // too, but some are written in another way
    static const char * const fonts[] = { SONY_FONT("DH-R-CGB"), SONY_FONT("SR-R-JPN"), SONY_FONT("YG-R-KOR"), NULL };
    static const char * const fonts_jpn[] = { SONY_FONT("SR-R-JPN"), SONY_FONT("DH-R-CGB"), SONY_FONT("YG-R-KOR"), NULL };
    s32 lang = -1;

    sysUtilGetSystemParamInt(SYSUTIL_SYSTEMPARAM_ID_LANG, &lang);
    texture_pointer = (u32 *) TTFInitGlyphs((u8 *) texture_pointer, (void *)comfortaa_regular_ttf, comfortaa_regular_ttf_size,
        lang == SYSUTIL_LANG_JAPANESE ? fonts_jpn : fonts);

    font_mem = texture_pointer;
    
    if (!menu_textures && menu_size)
        menu_textures = (png_texture *)calloc(menu_size, sizeof(png_texture));
    
    //Init Main Menu textures
    load_menu_texture(bgimg, png);
    load_menu_texture(cheat, png);
    load_menu_texture(circle_error_dark, png);
    load_menu_texture(circle_error_light, png);
    load_menu_texture(circle_loading_bg, png);
    load_menu_texture(circle_loading_seek, png);
    load_menu_texture(edit_ico_add, png);
    load_menu_texture(edit_ico_del, png);
    load_menu_texture(edit_shadow, png);
    load_menu_texture(footer_ico_circle, png);
    load_menu_texture(footer_ico_cross, png);
    load_menu_texture(footer_ico_lt, png);
    load_menu_texture(footer_ico_rt, png);
    load_menu_texture(footer_ico_square, png);
    load_menu_texture(footer_ico_triangle, png);
    load_menu_texture(header_dot, png);
    load_menu_texture(header_ico_abt, png);
    load_menu_texture(header_ico_cht, png);
    load_menu_texture(header_ico_opt, png);
    load_menu_texture(header_ico_xmb, png);
    load_menu_texture(header_line, png);
    load_menu_texture(help, png);
    load_menu_texture(mark_arrow, png);
    load_menu_texture(mark_line, png);
    load_menu_texture(opt_off, png);
    load_menu_texture(opt_on, png);
    load_menu_texture(scroll_bg, png);
    load_menu_texture(scroll_lock, png);
    load_menu_texture(titlescr_ico_abt, png);
    load_menu_texture(titlescr_ico_cht, png);
    load_menu_texture(titlescr_ico_opt, png);
    load_menu_texture(titlescr_ico_xmb, png);
    load_menu_texture(titlescr_ico_net, png);
    load_menu_texture(titlescr_logo, png);
}

// The pad buttons in the texts
static void RegisterButtons(void)
{
	RegisterSpecialCharacter(0x10,
		menu_textures[footer_ico_cross_png_index].texture.width / 1,
		4,
		1.2,
		1.2,
		menu_textures[footer_ico_cross_png_index]);
	RegisterSpecialCharacter(0x11,
		menu_textures[footer_ico_square_png_index].texture.width / 1,
		4,
		1.2,
		1.2,
		menu_textures[footer_ico_square_png_index]);
	RegisterSpecialCharacter(0x12,
		menu_textures[footer_ico_triangle_png_index].texture.width / 1,
		4,
		1.2,
		1.2,
		menu_textures[footer_ico_triangle_png_index]);
	RegisterSpecialCharacter(0x13,
		menu_textures[footer_ico_circle_png_index].texture.width / 1,
		4,
		1.2,
		1.2,
		menu_textures[footer_ico_circle_png_index]);
}

// Room for all the menu images: 15 MB when none is smaller than the bundled one
#define MENU_TEXTURES_SIZE  (20 * 1024 * 1024)

// Also called to change the theme.  The new images don't overwrite the ones in
// use, as the last frame may still be drawn: there is room for two sets.
void LoadTextures_Menu(void)
{
	static int set = 1;
	pngData image;
	u32 * texture_pointer; // use to assign texture space without changes texture_mem

	if (!font_mem) return; // fail!

	set = !set;
	texture_pointer = font_mem + set * (MENU_TEXTURES_SIZE / sizeof(u32));

	int cnt = 0;

	//Main Menu
	for (cnt = 0; cnt < menu_size; cnt++)
	{
		png_texture *tex = &menu_textures[cnt];

		// from the theme, if it has the image; the logo is always our own
		memset(&image, 0, sizeof(image));
		if (cnt == titlescr_logo_png_index ||
			!theme_load_image(tex->file, tex->buffer, tex->size, cnt == bgimg_png_index, &image))
			pngLoadFromBuffer(tex->buffer, tex->size, &image);

		if (cnt == titlescr_logo_png_index && theme_dark && image.bmp_out)
			theme_invert_image(&image);

		// copy texture datas from PNG to the RSX memory allocated for textures
		if (image.bmp_out)
		{
			memcpy(texture_pointer, image.bmp_out, image.pitch * image.height);
			free(image.bmp_out); // free the PNG because i don't need this datas
			tex->texture = image;
			tex->texture_off = tiny3d_TextureOffset(texture_pointer);      // get the offset (RSX use offset instead address)
			texture_pointer += ((image.pitch * image.height + 15) & ~15) / 4; // aligned to 16 bytes (it is u32) and update the pointer
		}
	}

	RegisterButtons();

	u32 tBytes __attribute__((unused)) = (texture_pointer - texture_mem) * sizeof(u32);   /* only logged */
	LOG("LoadTextures_Menu() :: Allocated %db (%.02fkb, %.02fmb) for textures\n", tBytes, tBytes / (float)1024, tBytes / (float)(1024 * 1024));
}

short *background_music = NULL;
int background_music_size = 48000*72*4; // initial size of buffer to decode (for 48000 samples x 72 seconds and 16 bit stereo as reference)
int effect_freq;
int effect_is_stereo;

void LoadSounds(void)
{
    //Initialize SPU
    u32 entry = 0;
    u32 segmentcount = 0;
    sysSpuSegment* segments;
    
    sysSpuInitialize(6, 5);
    sysSpuRawCreate(&spu, NULL);
    sysSpuElfGetInformation(spu_soundmodule_bin, &entry, &segmentcount);
    
    size_t segmentsize = sizeof(sysSpuSegment) * segmentcount;
    segments = (sysSpuSegment*)memalign(128, SPU_SIZE(segmentsize)); // must be aligned to 128 or it break malloc() allocations
    memset(segments, 0, segmentsize);

    sysSpuElfGetSegments(spu_soundmodule_bin, segments, segmentcount);

    sysSpuImageImport(&spu_image, spu_soundmodule_bin, 0);

    sysSpuRawImageLoad(spu, &spu_image);
    
    inited |= INITED_SPU;
    if(SND_Init(spu)==0)
        inited |= INITED_SOUNDLIB;
    
    background_music   = (short *) malloc(background_music_size);

    // decode the mp3 effect file included to memory. It stops by EOF or when samples exceed size_effects_samples
    DecodeAudio( (void *) background_music_mp3, background_music_mp3_size, background_music, &background_music_size, &effect_freq, &effect_is_stereo);

    // adjust the sound buffer sample correctly to the background_music_size
    {
        // SPU dma works aligned to 128 bytes. SPU module is designed to read unaligned buffers and it is better thing aligned buffers)

        short *temp = (short *)memalign(128, SPU_SIZE(background_music_size));

        memcpy((void *) temp, (void *) background_music, background_music_size);

        free(background_music);

        background_music =  temp;
    }
    
    SND_Pause(0);
}

void music_callback(int index, int sel)
{
    SND_PauseVoice(2, !sel);
}

void sort_callback(int index, int sel)
{
    doSort = sel;
}

void ani_callback(int index, int sel)
{
    doAni = sel;
}

void theme_callback(int index, int sel)
{
    static int current = -1;

    // at startup the theme is already loaded; with no themes there is only one
    if (current >= 0 && sel != current)
    {
        theme_select(sel);
        LoadTextures_Menu();
    }
    current = sel;
}

void plugin_callback(int index, int sel)
{
    menu_options_selections[index] = sel ? 1 : 0;
}

void legacy_callback(int index, int sel)
{
    menu_options_selections[index] = sel ? 1 : 0;
}

void startmsg_callback(int index, int sel)
{
    menu_options_selections[index] = sel ? 1 : 0;
}

void _unzip_cheat_db(void)
{
	if (extract_zip(ONLINE_LOCAL_CACHE "cheatdb.zip", USERLIST_PATH_HDD))
		show_dialog(0, "Successfully installed local cheat database");

	unlink_secure(ONLINE_LOCAL_CACHE "cheatdb.zip");
	WriteCheatsIndex();             // the plugin's title ID -> files index
}

void update_callback(int index, int sel)
{
    if (!sel)
        return;

    if (http_download(ONLINE_URL, "cheatdb.zip", ONLINE_LOCAL_CACHE "cheatdb.zip", 1))
        _unzip_cheat_db();

    menu_options_selections[index] = 0;
}

void vercheck_callback(int index, int sel)
{
    if (!sel)
        return;

	LOG("checking latest Artemis version at %s", ARTEMIS_UPDATE_URL);

	if (!http_download(ARTEMIS_UPDATE_URL, "", ONLINE_LOCAL_CACHE "ver.check", 0))
	{
		LOG("http request to %s failed", ARTEMIS_UPDATE_URL);
		return;
	}

	long size = getFileSize(ONLINE_LOCAL_CACHE "ver.check");
	char *buffer = readFile(ONLINE_LOCAL_CACHE "ver.check");

	if (!buffer)
		return;

	LOG("received %u bytes", size);
	buffer[size-1] = 0;

	static const char find[] = "\"name\":\"Artemis r";
	const char* start = strstr(buffer, find);
	if (!start)
	{
		LOG("no name found");
		return;
	}

	LOG("found name");
	start += strlen(find) - 1;

	char* end = strchr(start, '"');
	if (!end)
	{
		LOG("no end of name found");
		return;
	}

	*end = 0;
	LOG("latest version is %s", start);

	if (stricmp(VERSION, start) == 0)
	{
		LOG("no new version found");
		return;
	}

	start = strstr(end+1, "\"browser_download_url\":\"");
	if (!start)
		return;

	start += 24;
	end = strstr(start, "\"");
	if (!end)
	{
		LOG("no download URL found");
		return;
	}

	*end = 0;
	LOG("download URL is %s", start);

	if (show_dialog(1, "New version available! Download update?"))
	{
		if (http_download(start, "", "/dev_hdd0/packages/artemis-ps3.pkg", 1))
			show_dialog(0, "Update downloaded!");
		else
			show_dialog(0, "Download error!");
	}
}

void clearcache_callback(int index, int sel)
{
	DIR *d;
	struct dirent *dir;
	char dataPath[256];

	if (!sel)
		return;

	d = opendir(ONLINE_LOCAL_CACHE);
	if (!d)
		return;

	LOG("Cleaning folder '%s'...", ONLINE_LOCAL_CACHE);

	while ((dir = readdir(d)) != NULL)
	{
		if (strcmp(dir->d_name, ".") != 0 && strcmp(dir->d_name, "..") != 0)
		{
			snprintf(dataPath, sizeof(dataPath), "%s" "%s", ONLINE_LOCAL_CACHE, dir->d_name);
			LOG("Removing %s", dataPath);
			unlink_secure(dataPath);
		}
	}
	closedir(d);
    menu_options_selections[index] = 0;

	show_dialog(0, "Successfully cleaned local cache folder");
}

void ReloadUserCheats(void)
{
    init_loading_screen("Loading cheats...");

    if (user_game_list)
    {
        UnloadGameList(user_game_list, user_game_count);
        user_game_count = 0;
        user_game_list = NULL;
    }
    
    int gmc[1];
    user_game_list = ReadUserList((int *)gmc);
    user_game_count = *gmc;
    if (doSort)
        QSortGameList(user_game_list, user_game_count);

    stop_loading_screen();
}

void ReloadOnlineCheats(void)
{
    init_loading_screen("Loading online cheats...");

    if (online_game_list)
    {
        UnloadGameList(online_game_list, online_game_count);
        online_game_count = 0;
        online_game_list = NULL;
    }

    int gmc[1];
    online_game_list = ReadOnlineList((int *)gmc);
    online_game_count = *gmc;
    if (doSort)
        QSortGameList(online_game_list, online_game_count);

    stop_loading_screen();
}

void FilterUserGames(void)
{
    if (filter_user_count)
    {
        user_game_count = filter_user_count;
        filter_user_count = 0;
    }
    else
    {
        if (!user_installed_titleids_count)
            LoadGames();

        filter_user_count = user_game_count;
        user_game_count = FilterInstalledGameList(user_game_list, user_game_count, user_installed_titleids, user_installed_titleids_count);
    }
    LOG("Filter complete (%d games)", user_game_count);

    if (doSort)
        QSortGameList(user_game_list, user_game_count);
}

void FilterOnlineGames(void)
{
    if (filter_online_count)
    {
        online_game_count = filter_online_count;
        filter_online_count = 0;
    }
    else
    {
        if (!user_installed_titleids_count)
            LoadGames();

        filter_online_count = online_game_count;
        online_game_count = FilterInstalledGameList(online_game_list, online_game_count, user_installed_titleids, user_installed_titleids_count);

    }
    LOG("Filter complete (%d games)", online_game_count);

    if (doSort)
        QSortGameList(online_game_list, online_game_count);
}

void SetMenu(int id)
{   
    switch (menu_id) //Leaving menu
    {
        case 0: //Main Menu
            
            break;
        case 1: //Cheats Offline Menu
            
            break;
        case 2: //Cheats Online Menu
            
            break;
        case 3: //About Menu
            
            break;
        case 4: //Options Menu
            
            break;
        case 5: //Cheat Selection Menu
            
            break;
        case 6: //Cheat View Menu
            if (doAni)
	    		Draw_CheatsMenu_View_Ani_Exit();
            break;
        case 7: //Cheat Option Menu
            if (doAni)
    			Draw_CheatsMenu_Options_Ani_Exit();
            break;
    }
    
    switch (id) //going to menu
    {
        case 0: //Main Menu
            if (doAni || menu_id == 0) //if load animation
                Draw_MainMenu_Ani();
            break;
        case 1: //Cheats Offline Menu
            if (!user_game_list)
                ReloadUserCheats();

            if (doAni)
                Draw_UserCheatsMenu_Ani(user_game_list, user_game_count);
            break;
        case 2: //Cheats Online Menu
            if (!online_game_list)
                ReloadOnlineCheats();

            if (doAni)
                Draw_UserCheatsMenu_Ani(online_game_list, online_game_count);
            break;
        case 3: //About Menu
            if (doAni)
                Draw_AboutMenu_Ani();
            break;
        case 4: //Options Menu
            if (doAni)
                Draw_OptionsMenu_Ani();
            break;
        case 5: //Cheat Selection Menu
            if (menu_id == 1 || menu_id == 2) //if entering from game list, don't keep index, otherwise keep
                menu_old_sel[5] = 0;
			if (doAni && menu_id != 7 && menu_id != 6)
                Draw_CheatsMenu_Selection_Ani();
            break;
        case 6: //Cheat View Menu
            menu_old_sel[6] = 0;
            if (doAni)
                Draw_CheatsMenu_View_Ani();
            break;
        case 7: //Cheat Option Menu
            menu_old_sel[7] = 0;
            if (doAni)
                Draw_CheatsMenu_Options_Ani();
            break;
    }
    
    menu_old_sel[menu_id] = menu_sel;
    if (last_menu_id[menu_id] != id)
        last_menu_id[id] = menu_id;
    menu_id = id;
    
    menu_sel = menu_old_sel[menu_id];
}

void move_letter_back(struct game_entry * games, int game_count)
{
	int i;
	char ch = toupper(games[menu_sel].name[0]);

	if ((ch > '\x29') && (ch < '\x40'))
	{
		menu_sel = 0;
		return;
	}

	for (i = menu_sel; (i > 0) && (ch == toupper(games[i].name[0])); i--) {}

	menu_sel = i;
}

void move_letter_fwd(struct game_entry * games, int game_count)
{
	int i;
	char ch = toupper(games[menu_sel].name[0]);

	if (ch == 'Z')
	{
		menu_sel = game_count - 1;
		return;
	}
	
	for (i = menu_sel; (i < game_count - 2) && (ch == toupper(games[i].name[0])); i++) {}

	menu_sel = i;
}

void move_selection_back(int game_count, int steps)
{
    menu_sel -= steps;
	if ((menu_sel == -1) && (steps == 1))
		menu_sel = game_count - 1;
    else if (menu_sel < 0)
		menu_sel = 0;
}

void move_selection_fwd(int game_count, int steps)
{
	menu_sel += steps;
	if ((menu_sel == game_count) && (steps == 1))
		menu_sel = 0;
	else if (menu_sel >= game_count)
    	menu_sel = game_count - 1;
}

// Resets new frame
void drawScene(void)
{   
    tiny3d_Project2D(); // change to 2D context (remember you it works with 848 x 512 as virtual coordinates)
    
    char * userc, * onlinec;
    int max = 0;
    
    switch (menu_id)
    {
        case 0:
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_LEFT)
                {
					move_selection_back(5, 1);
                }
                else if(paddata[0].BTN_RIGHT)
                {
					move_selection_fwd(5, 1);
                }
                else if (paddata[0].BTN_CROSS)
                {
                    switch (menu_sel)
                    {
                        case 0: //start (install MAMBA, load artemis_ps3.sprx, write cheats to /dev_hdd0/tmp/art.txt)
                            userc = ParseActivatedGameList(user_game_list, user_game_count);
                            onlinec = ParseActivatedGameList(online_game_list, online_game_count);
                            
                            writeFile("/dev_hdd0/tmp/art.txt", userc, onlinec);
                            WritePluginConfig();
                            
                            free (userc);
							free (onlinec);

                            int plugin_ok = 1;

                            switch (isArtemisLoaded())
                            {
                            case ARTEMIS_PLUGIN_NOT_LOADED:
                                LOG("COBRA: Loading Artemis\n");
                                cobra_mamba_load_prx_module(ARTEMIS_PLUGIN_SLOT, ARTEMIS_PATH "artemis_ps3.sprx", 0, 0);
                                ring_buzzer_simple(); //1 Beep
                                break;

                            case ARTEMIS_PLUGIN_SLOT:
                            case ARTEMIS_PLUGIN_LOADED:
                                LOG("COBRA: Artemis is already running\n");
                                ring_buzzer_simple(); //1 Beep
                                break;

                            default:
                                plugin_ok = 0;
                                ring_buzzer_triple();
                                break;
                            }

                            // The menu plugin attaches from its own menu (or with
                            // START held in game, if the legacy hotkeys are on)
                            if (plugin_ok && USE_PLUGIN())
                                show_dialog(0, USE_LEGACY_KEYS() ?
                                               "Cheats saved. Start your game, then hold " GLYPH_START " to attach and write the cheats, "
                                               "or " GLYPH_SELECT " to detach. The Artemis menu is still available: press "
                                               GLYPH_PS " to open the XMB, then " GLYPH_L1 " + " GLYPH_R1 "." :
                                               "Cheats saved. Start your game, then press "
                                               GLYPH_PS " to open the XMB and " GLYPH_L1 " + " GLYPH_R1
                                               " for the Artemis menu: turn cheats on or off and attach to the game.");
                            
                            //Clear boot history
                            DeleteBootHistory();
                            
                            close_art = 1;
                            return;
                        case 1: //Cheats menu
                            SetMenu(1);
                            return;
                        case 2: //Online Cheats menu
                            SetMenu(2);
                            return;
                        case 3: //Options menu
                            SetMenu(4);
                            return;
                        case 4: //About menu
                            SetMenu(3);
                            return;
                    }
                }
                else if(paddata[0].BTN_CIRCLE && show_dialog(1, "Exit to XMB?"))
                {
                	close_art = 1;
                }
                else if(paddata[0].BTN_SQUARE && 
                        (isArtemisLoaded() == ARTEMIS_PLUGIN_SLOT) &&
                        show_dialog(1, "Remove Artemis plugin from memory?"))
                {
                    LOG("Unloading Artemis Plugin\n");
                    cobra_mamba_unload_prx_module(ARTEMIS_PLUGIN_SLOT);
                    ring_buzzer_simple(); //1 Beep
                }
            }
            
            Draw_MainMenu();
            
            break;
        case 1: //Offline Cheats Menu
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_UP)
                {
					move_selection_back(user_game_count, 1);
                }
                else if(paddata[0].BTN_DOWN)
                {
					move_selection_fwd(user_game_count, 1);
                }
                else if (paddata[0].BTN_LEFT)
                {
					move_selection_back(user_game_count, 5);
                }
                else if (paddata[0].BTN_L1)
                {
					move_selection_back(user_game_count, 25);
                }
                else if (paddata[0].BTN_L2)
                {
					move_letter_back(user_game_list, user_game_count);
                }
                else if (paddata[0].BTN_RIGHT)
                {
					move_selection_fwd(user_game_count, 5);
                }
                else if (paddata[0].BTN_R1)
                {
					move_selection_fwd(user_game_count, 25);
                }
                else if (paddata[0].BTN_R2)
                {
					move_letter_fwd(user_game_list, user_game_count);
                }
                else if (paddata[0].BTN_CIRCLE)
                {
                    SetMenu(0);
                    return;
                }
                else if (paddata[0].BTN_CROSS)
                {
					if (!user_game_list[menu_sel].codes)
					{
						int sz = 0;
						user_game_list[menu_sel].codes = ReadNCL(user_game_list[menu_sel].path, &sz);
						user_game_list[menu_sel].code_count = sz;
					}
                    if (doSort)
                        user_game_list[menu_sel] = QSortCodeList(user_game_list[menu_sel]);
                    selected_entry = user_game_list[menu_sel];
                    SetMenu(5);
                    return;
                }
                else if (paddata[0].BTN_TRIANGLE)
                {
                    FilterUserGames();
                    menu_sel = 0;
                }
                else if (paddata[0].BTN_SQUARE)
                {
                    ReloadUserCheats();
                }
            }
            
            Draw_UserCheatsMenu(user_game_list, user_game_count, menu_sel, 0xFF);
            break;
        case 2: //Online Cheats Menu
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_UP)
                {
					move_selection_back(online_game_count, 1);
                }
                else if(paddata[0].BTN_DOWN)
                {
					move_selection_fwd(online_game_count, 1);
                }
                else if (paddata[0].BTN_LEFT)
                {
					move_selection_back(online_game_count, 5);
                }
                else if (paddata[0].BTN_L1)
                {
					move_selection_back(online_game_count, 25);
                }
                else if (paddata[0].BTN_L2)
                {
					move_letter_back(online_game_list, online_game_count);
                }
                else if (paddata[0].BTN_RIGHT)
                {
					move_selection_fwd(online_game_count, 5);
                }
                else if (paddata[0].BTN_R1)
                {
					move_selection_fwd(online_game_count, 25);
                }
                else if (paddata[0].BTN_R2)
                {
					move_letter_fwd(online_game_list, online_game_count);
                }
                else if (paddata[0].BTN_CIRCLE)
                {
                    SetMenu(0);
                    return;
                }
                else if (paddata[0].BTN_CROSS)
                {
					if (!online_game_list[menu_sel].codes)
					{
						int sz = 0;
						online_game_list[menu_sel].codes = ReadOnlineNCL(online_game_list[menu_sel].path, &sz);
						online_game_list[menu_sel].code_count = sz;
					}
                    if (doSort)
                        online_game_list[menu_sel] = QSortCodeList(online_game_list[menu_sel]);
                    selected_entry = online_game_list[menu_sel];
                    SetMenu(5);
                    return;
                }
                else if (paddata[0].BTN_SQUARE)
                {
                    ReloadOnlineCheats();
                }
                else if (paddata[0].BTN_TRIANGLE)
                {
                    FilterOnlineGames();
                    menu_sel = 0;
                }
            }

            Draw_UserCheatsMenu(online_game_list, online_game_count, menu_sel, 0xFF);
            break;
        case 3: //About Menu
            
            // Check the pads.
            if (readPad(0))
            {
                if (paddata[0].BTN_CIRCLE)
                {
                    SetMenu(0);
                    return;
                }
            }
            
            Draw_AboutMenu();
            break;
        case 4: //Options Menu
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_UP)
                {
					move_selection_back(menu_options_maxopt, 1);
                }
                else if(paddata[0].BTN_DOWN)
                {
					move_selection_fwd(menu_options_maxopt, 1);
                }
                else if (paddata[0].BTN_CIRCLE)
                {
					SaveOptions();
                    SetMenu(0);
                    return;
                }
                else if (paddata[0].BTN_LEFT)
                {
					if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_BOOL)
						menu_options_selections[menu_sel] = !menu_options_selections[menu_sel];
					else if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_LIST)
					{
						if (menu_options_selections[menu_sel] > 0)
							menu_options_selections[menu_sel]--;
						else
							menu_options_selections[menu_sel] = menu_options_maxsel[menu_sel] - 1;
					}
					else if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_INC)
						menu_options_selections[menu_sel]--;
                    
					menu_options_options[menu_sel].callback(menu_sel, menu_options_selections[menu_sel]);
                }
				else if (paddata[0].BTN_CROSS || paddata[0].BTN_RIGHT)
				{
					if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_BOOL)
						menu_options_selections[menu_sel] = !menu_options_selections[menu_sel];
					else if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_LIST)
					{
						if (menu_options_selections[menu_sel] < (menu_options_maxsel[menu_sel] - 1))
							menu_options_selections[menu_sel]++;
						else
							menu_options_selections[menu_sel] = 0;
					}
					else if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_INC)
						menu_options_selections[menu_sel]++;
					else if (menu_options_options[menu_sel].type == ARTEMIS_OPTION_CALL)
						menu_options_selections[menu_sel] = 1;
					

					menu_options_options[menu_sel].callback(menu_sel, menu_options_selections[menu_sel]);
				}
            }
            
            Draw_OptionsMenu();
            break;
        case 5: //Cheats Selection Menu
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_UP)
                {
					move_selection_back(selected_entry.code_count, 1);
                }
                else if(paddata[0].BTN_DOWN)
                {
					move_selection_fwd(selected_entry.code_count, 1);
                }
                else if (paddata[0].BTN_LEFT)
                {
					move_selection_back(selected_entry.code_count, 5);
                }
                else if (paddata[0].BTN_RIGHT)
                {
					move_selection_fwd(selected_entry.code_count, 5);
                }
                else if (paddata[0].BTN_CIRCLE)
                {
                    SetMenu(last_menu_id[5]);
                    return;
                }
                else if (paddata[0].BTN_CROSS)
                {
                    selected_entry.codes[menu_sel].activated = !selected_entry.codes[menu_sel].activated;
                    
                    if (selected_entry.codes[menu_sel].activated)
                    {
                        //Check if option code
                        if (!selected_entry.codes[menu_sel].options)
                        {
                            int size[1];
                            selected_entry.codes[menu_sel].options = ReadOptions(selected_entry.codes[menu_sel], (int *)size);
                            selected_entry.codes[menu_sel].options_count = size[0];
                        }
                        
                        if (selected_entry.codes[menu_sel].options)
                        {
                            selected_centry = selected_entry.codes[menu_sel];
                            option_index = 0;
                            SetMenu(7);
                            return;
                        }
                    }
                }
                else if (paddata[0].BTN_SQUARE)
                {
                    if (selected_entry.codes[menu_sel].activated)
                    {
                        selected_entry.codes[menu_sel].cwrite = !selected_entry.codes[menu_sel].cwrite;
                    }
                }
                else if (paddata[0].BTN_TRIANGLE)
                {
                    selected_centry = selected_entry.codes[menu_sel];
                    SetMenu(6);
                    return;
                }
                else if (paddata[0].BTN_START)
                {
                    SetMenu(0);
                    return;
                }
            }
            
            Draw_CheatsMenu_Selection(menu_sel, 0xFFFFFFFF);
            break;
        case 6: //Cheat View Menu
            
            //Calc max
            max = 0;
            const char * str;
            for(str = selected_centry.codes; *str; ++str)
                max += *str == '\n';
            //max += -((512 - (120*2))/18) + 1; //subtract the max per page
            if (max <= 0)
                max = 1;
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_UP)
                {
					move_selection_back(max, 1);
                }
                else if(paddata[0].BTN_DOWN)
                {
					move_selection_fwd(max, 1);
                }
                else if (paddata[0].BTN_CIRCLE)
                {
                    SetMenu(last_menu_id[6]);
                    return;
                }
                else if (paddata[0].BTN_CROSS)
                {
                    EditCodeLine(menu_sel);
                }
                else if (paddata[0].BTN_TRIANGLE)
                {
                    RenameCode();
                }
            }
            
            Draw_CheatsMenu_View();
            break;
        case 7: //Cheat Option Menu
            
            //Calc max
            max = selected_centry.options[option_index].size;
            
            // Check the pads.
            if (readPad(0))
            {
                if(paddata[0].BTN_UP)
                {
					move_selection_back(max, 1);
                }
                else if(paddata[0].BTN_DOWN)
                {
					move_selection_fwd(max, 1);
                }
                else if (paddata[0].BTN_CIRCLE)
                {
                    selected_entry.codes[menu_old_sel[last_menu_id[7]]].activated = 0;
                    SetMenu(last_menu_id[7]);
                    return;
                }
                else if (paddata[0].BTN_CROSS)
                {
                    selected_entry.codes[menu_old_sel[last_menu_id[7]]].options[option_index].sel = menu_sel;
                    option_index++;
                    
                    if (option_index >= selected_entry.codes[menu_old_sel[last_menu_id[7]]].options_count)
                    {
                        SetMenu(last_menu_id[7]);
                        return;
                    }
                    else
                        menu_sel = 0;
                }
            }
            
            Draw_CheatsMenu_Options();
            break;
    }
}

void exiting(void)
{
	settings_wait();        // a save started from the Options menu
	http_end();
    sysModuleUnload(SYSMODULE_PNGDEC);
}

/*
    Program start
*/
s32 main(s32 argc, const char* argv[])
{
	dbglogger_init();

	http_init();

    tiny3d_Init(1024*1024);
    // use the full screen (tiny3d leaves a border by default)
    tiny3d_UserViewport(1, 0, 0, // 2D position
        (float) (Video_Resolution.width / 848.0f),  (float) (Video_Resolution.height / 512.0f),   // 2D scale
        (float) (Video_Resolution.width / 1920.0f), (float) (Video_Resolution.height / 1080.0f)); // 3D scale

    ioPadInit(7);
    
    sysModuleLoad(SYSMODULE_PNGDEC);

    atexit(exiting); // Tiny3D register the event 3 and do exit() call when you exit  to the menu

    // register exit callback
    if(sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sys_callback, NULL)==0) inited |= INITED_CALLBACK;
    
    // Load the fonts
    LoadTexture();

    // The settings: the theme is one of them
    theme_list();
    menu_options_maxopt = 0;
    while (menu_options_options[menu_options_maxopt].name)
        menu_options_maxopt++;
    
    menu_options_maxsel = (int *)calloc(menu_options_maxopt, sizeof(int));
    menu_options_selections = (int *)calloc(menu_options_maxopt, sizeof(int));    
    
    int i = 0;
    for (i = 0; i < menu_options_maxopt; i++)
    {
        menu_options_maxsel[i] = 0;
		if (menu_options_options[i].type == ARTEMIS_OPTION_LIST)
		{
			while (menu_options_options[i].options[menu_options_maxsel[i]])
				menu_options_maxsel[i]++;
		}
    }
    
    LoadOptions();
    theme_select(menu_options_selections[OPT_THEME]);

    LoadTextures_Menu();
    LoadSounds();
    
	// Setup font
    SetExtraSpace(5);
	SetCurrentFont(0);

    videoState state;
    assert(videoGetState(0, 0, &state) == 0); // Get the state of the display
    assert(state.state == 0); // Make sure display is enabled
    
    videoResolution res;
    assert(videoGetResolution(state.displayMode.resolution, &res) == 0);
    LOG("Resolution: %d by %d", res.width, res.height);
    screen_width = res.width;
    screen_height = res.height;

    // Create directories
    sysLv2FsMkdir(ONLINE_LOCAL_CACHE, 0777);
    sysLv2FsMkdir(USERLIST_PATH_HDD, 0777);
    sysLv2FsMkdir(THEMES_PATH, 0777);
    
    // Unpack cheat database on first run (it writes the plugin's index too)
    if (file_exists(ONLINE_LOCAL_CACHE "cheatdb.zip") == SUCCESS)
        _unzip_cheat_db();

    SND_SetInfiniteVoice(2, (effect_is_stereo) ? VOICE_STEREO_16BIT : VOICE_MONO_16BIT, effect_freq, 0, background_music, background_music_size, 255, 255);
    
    //Set options
    for (i = 0; i < menu_options_maxopt; i++)
        menu_options_options[i].callback(i, menu_options_selections[i]);

    SetMenu(0);
    
    while (!close_art)
    {       
        tiny3d_Clear(0xff000000, TINY3D_CLEAR_ALL);

        // Enable alpha Test
        tiny3d_AlphaTest(1, 0x10, TINY3D_ALPHA_FUNC_GEQUAL);

        // Enable alpha blending.
        tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
            TINY3D_BLEND_FUNC_SRC_ALPHA_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_RGB_ONE_MINUS_SRC_ALPHA,
            TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
                    
        int drawn_menu = menu_id;
        drawScene();

        // Switched to another menu: nothing was drawn after its animation, so
        // start a new frame instead of showing this one
        if (menu_id != drawn_menu)
            continue;
        
        //Draw help
        if (menu_pad_help[menu_id])
        {
            u8 alpha = 0xFF;
            if (idle_time > 80)
            {
                int dec = (idle_time - 80) * 4;
                if (dec > alpha)
                    dec = alpha;
                alpha -= dec;
            }
            
            SetFontSize(18, 16);
            SetCurrentFont(0);
            SetFontAlign(1);
            SetFontColor(text_color | alpha, 0);
            DrawString(0, 480, (char *)menu_pad_help[menu_id]);
            SetFontAlign(0);
        }
        
        tiny3d_Flip();
        
        /* Alpha calculation to control Highlight pulse */
        if (highlight_pulse) {
            highlight_alpha += highlight_amount;
            if (highlight_alpha > 128) {
                highlight_alpha = 128;
                pause_pulse++;
                if (pause_pulse >= 12) {
                    highlight_amount = -3;
                    pause_pulse = 0;
                }
            } else if (highlight_alpha < 32) {
                highlight_amount = 3;
                highlight_alpha = 32;
            }
        }
        else {
            highlight_alpha = 128;  
        }
    }
    
    release_all();
    return 0;
}
