#include <unistd.h>
#include <string.h>
#include <pngdec/pngdec.h>
#include <stdio.h>

#include "codes.h"
#include "menu.h"
#include "theme.h"
#include "menu_options.h"

#include <tiny3d.h>
#include <libfont.h>

#define MENU_OPTION_OFF         700
#define MENU_OPTION_WIDTH       220     // of a list's value, centered as the on/off icons
#define MENU_OPTION_TOP         80
#define MENU_OPTION_ROW         30
#define MENU_OPTION_GROUP_GAP   5       // more space above the second group

static void DrawOptionList(int ind, int y_off)
{
	char value[256], text[272];

	snprintf(value, sizeof(value), "%s", menu_options_options[ind].options[menu_options_selections[ind]]);
	FitString(value, MENU_OPTION_WIDTH);
	snprintf(text, sizeof(text), "<  %s  >", value);
	DrawString(MENU_OPTION_OFF - 19, y_off, text);
}

static void DrawOptionIcon(int icon, int y_off, u8 alpha)
{
	int w = (int)(menu_textures[icon].texture.width / 1.8);
	int h = (int)(menu_textures[icon].texture.height / 1.8);

	DrawTexture(menu_textures[icon], MENU_OPTION_OFF - 29, y_off, 0, w, h, 0xFFFFFF00 | alpha);
}

// The options, under the titles of their groups, with row sel marked
static void DrawOptions(int sel, u8 alpha)
{
	int i, ind, y_off = MENU_OPTION_TOP;
	char value[24];

	SetFontSize(14, 16);
	for (ind = 0; menu_options_options[ind].name; ind++)
	{
		const option * opt = &menu_options_options[ind];
		// has no effect while the option it needs is off (0 = on)
		u8 a = (opt->needs && menu_options_selections[opt->needs] != 0) ? alpha * 3 / 8 : alpha;

		if (opt->group)
		{
			if (ind)
				y_off += MENU_OPTION_GROUP_GAP;
			SetCurrentFont(font_comfortaa_bold);
			SetFontColor(text_color | alpha, 0x00000000);
			DrawString(MENU_ICON_OFF, y_off, (char *)opt->group);
			y_off += MENU_OPTION_ROW;
		}

		SetCurrentFont(font_comfortaa_regular);
		SetFontColor(text_color | a, 0x00000000);
		DrawString(MENU_ICON_OFF + MENU_TITLE_OFF, y_off, opt->name);

		switch (opt->type)
		{
			case ARTEMIS_OPTION_BOOL:
				DrawOptionIcon(menu_options_selections[ind] == 0 ? opt_on_png_index : opt_off_png_index, y_off - 3, a);
				break;
			case ARTEMIS_OPTION_CALL:
				DrawOptionIcon(footer_ico_cross_png_index, y_off + 2, a);
				break;
			case ARTEMIS_OPTION_LIST:
				SetFontAlign(3);
				DrawOptionList(ind, y_off);
				SetFontAlign(0);
				break;
			case ARTEMIS_OPTION_INC:
				snprintf(value, sizeof(value), "- %d +", menu_options_selections[ind]);
				DrawString((MENU_OPTION_OFF - 18) - (WidthFromStr((u8*)value) / 2), y_off, value);
				break;
		}

		if (sel == ind)
			for (i = 0; i < 848; i++)
				DrawTexture(menu_textures[mark_line_png_index], i, y_off, 0, menu_textures[mark_line_png_index].texture.width, menu_textures[mark_line_png_index].texture.height, 0xFFFFFF00 | alpha);

		y_off += MENU_OPTION_ROW;
	}
	SetFontColor(text_color | alpha, 0x00000000);
}

void Draw_OptionsMenu_Ani(void)
{
    int div = 12, max = MENU_ANI_MAX, ani = 0;
    for (ani = 0; ani < max; ani++)
    {
        tiny3d_Clear(0xff000000, TINY3D_CLEAR_ALL);
        
        tiny3d_AlphaTest(1, 0x10, TINY3D_ALPHA_FUNC_GEQUAL);
        
        tiny3d_BlendFunc(1, TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
            TINY3D_BLEND_FUNC_SRC_ALPHA_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_RGB_ONE_MINUS_SRC_ALPHA,
            TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD);
        
        tiny3d_Project2D();
        
		DrawHeader_Ani(menu_textures[header_ico_opt_png_index], "Options", NULL, text_color, 0xffffffff, ani, div);
        
		u8 icon_a = (u8)(((ani * 2) > 0xFF) ? 0xFF : (ani * 2));
        int _game_a = (int)(icon_a - (max / 2)) * 2;
        if (_game_a > 0xFF)
            _game_a = 0xFF;
        u8 game_a = (u8)(_game_a < 0 ? 0 : _game_a);
        
        if (game_a > 0)
            DrawOptions(menu_old_sel[4], game_a);
        
        tiny3d_Flip();
        
        if (game_a == 0xFF)
            return;
    }
}

void Draw_OptionsMenu(void)
{
	DrawHeader(menu_textures[header_ico_opt_png_index], 0, "Options", NULL, text_color | 0xff, 0xffffffff, 0);
	DrawOptions(menu_sel, 0xFF);
}
