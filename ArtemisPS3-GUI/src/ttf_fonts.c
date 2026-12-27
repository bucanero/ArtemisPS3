#include <ft2build.h>
#include <freetype/freetype.h> 
#include <freetype/ftglyph.h>
#include <string.h>
#include <pngdec/pngdec.h>
#include <tiny3d.h>
#include "libfont.h"

/******************************************************************************************************************************************************/
/* TTF functions to load and convert fonts         
 * From fonts_from_ttf Tiny3D sample                                                                                                    */
 /*****************************************************************************************************************************************************/

int ttf_inited = 0;

FT_Library freetype;
FT_Face face;

/* TTFLoadFont can load TTF fonts from device or from memory:
path = path to the font or NULL to work from memory
from_memory = pointer to the font in memory. It is ignored if path != NULL.
size_from_memory = size of the memory font. It is ignored if path != NULL.
*/
int TTFLoadFont(char * path, void * from_memory, int size_from_memory)
{
   
    if(!ttf_inited)
        FT_Init_FreeType(&freetype);
    ttf_inited = 1;

    if(path) {
        if(FT_New_Face(freetype, path, 0, &face)) return -1;
    } else {
        if(FT_New_Memory_Face(freetype, from_memory, size_from_memory, 0, &face)) return -1;
        }

    return 0;
}

/* release all */
void TTFUnloadFont()
{
   FT_Done_FreeType(freetype);
   ttf_inited = 0;
}

/* function to render the character
chr : character from 0 to 255
bitmap: u8 bitmap passed to render the character character (max 256 x 256 x 1 (8 bits Alpha))
*w : w is the bitmap width as input and the width of the character (used to increase X) as output
*h : h is the bitmap height as input and the height of the character (used to Y correction combined with y_correction) as output
y_correction : the Y correction to display the character correctly in the screen
*/

/*
So basically libfont sucks (Not the TTF library).
If a character is greater than the set width (I'm talking to you W) then it just cuts it off... Which looks ugly.
So I've gone ahead and done a hackish patch to make it shrink it down so that it looks like a regular character.
- Dnawrkshp
*/
int doShrinkChar = 0;
void TTF_to_Bitmap(uint8_t chr, uint8_t * bitmap, short *w, short *h, short *y_correction)
{
    int width = *w;
    
    TTF_to_Bitmap_loop: ;
    FT_Set_Pixel_Sizes(face, (width), (*h));
    
    FT_GlyphSlot slot = face->glyph;

    if(FT_Load_Char(face, (char) chr, FT_LOAD_RENDER )) {(*w) = 0; return;}
    
    if (slot->bitmap.width > *w && width == *w)
    {
        width = (int)((float)*w * ((float)*w / (float)slot->bitmap.width)) - 1;
        goto TTF_to_Bitmap_loop;
    }
    
    memset(bitmap, 0, (*w) * (*h));
    
    int n, m, ww, mm;

    *y_correction = (*h) - 1 - slot->bitmap_top;
    
    ww = 0;
    
    if (doShrinkChar)
    {
        float mRatio = 0;
        for(n = 0; n < slot->bitmap.rows; n++) {
            for (m = 0; m < slot->bitmap.width; m++) {
                
                mRatio = (float)(slot->bitmap.width+1) / (float)(*w);
                if (mRatio > 1)
                {
                    mm = (int)((float)m * mRatio);
                    
                    bitmap[m] = (uint8_t) slot->bitmap.buffer[ww + mm];
                }
                else
                {
                    mm = m;
                    //if(m >= (*w) || n >= (*h)) continue;
                    bitmap[m] = (uint8_t) slot->bitmap.buffer[ww + mm];
                }
            }
        
            bitmap += *w;
            ww += slot->bitmap.width;
        }
        
        int width = ((slot->advance.x + 31) >> 6) + ((slot->bitmap_left < 0) ? -slot->bitmap_left : 0) - 1;
        *h = slot->bitmap.rows;
        
        if (width < *w)
            *w = width;
    }
    else
    {
        for(n = 0; n < slot->bitmap.rows; n++) {
            for (m = 0; m < slot->bitmap.width; m++) {
                    
                    if(m >= (*w) || n >= (*h)) continue;
                    
                    bitmap[m] = (uint8_t) slot->bitmap.buffer[ww + m];
                }
        
            bitmap += *w;
            ww += slot->bitmap.width;
        }
        
        *w = ((slot->advance.x + 31) >> 6) + ((slot->bitmap_left < 0) ? -slot->bitmap_left : 0) - 1;
        *h = slot->bitmap.rows;
    }
}

/* Glyphs of the characters out of the bitmap fonts (from U+0100): each one is
   rendered when it is first drawn, with the first font that has it. When all
   the textures are taken, the one that wasn't drawn for the longest time is
   used again: there are many more than one screen shows. */

#define MAX_GLYPHS      1536        // 2 KB of texture each
#define MAX_GLYPH_FONTS 4
#define GLYPH_LISTS     256

static FT_Library glyph_library;
static FT_Face glyph_font[MAX_GLYPH_FONTS];
static int glyph_fonts = 0;

static ttf_glyph glyphs[MAX_GLYPHS];
static u16 * glyph_textures;
static short glyph_list[GLYPH_LISTS];   // by the low bits of the character
static int glyph_count = 0;
static u32 glyph_clock = 0;

u8 * TTFInitGlyphs(u8 * texture, void * font, int font_size, const char * const * paths)
{
    int n;

    for (n = 0; n < GLYPH_LISTS; n++)
        glyph_list[n] = -1;

    if (FT_Init_FreeType(&glyph_library))
        return texture;

    if (!FT_New_Memory_Face(glyph_library, font, font_size, 0, &glyph_font[glyph_fonts]))
        glyph_fonts++;

    // these stay open: only the glyphs that are drawn are read
    for (; *paths && glyph_fonts < MAX_GLYPH_FONTS; paths++)
        if (!FT_New_Face(glyph_library, *paths, 0, &glyph_font[glyph_fonts]))
            glyph_fonts++;

    texture = (u8 *) ((((long) texture) + 127) & ~127);
    glyph_textures = (u16 *) texture;

    return texture + MAX_GLYPHS * TTF_GLYPH_SIZE * TTF_GLYPH_SIZE * 2;
}

/* The glyph of index in face, at the size of the bitmap fonts, or smaller if
   it doesn't fit in the texture. Returns NULL if it can't be rendered. */
static FT_GlyphSlot RenderGlyph(FT_Face face, FT_UInt index)
{
    int size = TTF_GLYPH_SIZE;

    while (size >= TTF_GLYPH_SIZE / 2)
    {
        if (FT_Set_Pixel_Sizes(face, size, size) || FT_Load_Glyph(face, index, FT_LOAD_RENDER))
            return NULL;
        if (face->glyph->bitmap.width <= TTF_GLYPH_SIZE && face->glyph->bitmap.rows <= TTF_GLYPH_SIZE)
            break;
        size--;
    }
    return face->glyph;
}

static ttf_glyph * NewGlyph(void)
{
    int n, old = 0;
    short * link;

    if (glyph_count < MAX_GLYPHS)
        return &glyphs[glyph_count++];

    for (n = 1; n < MAX_GLYPHS; n++)
        if (glyph_clock - glyphs[n].used > glyph_clock - glyphs[old].used)
            old = n;

    for (link = &glyph_list[glyphs[old].chr % GLYPH_LISTS]; *link != old; link = &glyphs[*link].next)
        ;
    *link = glyphs[old].next;
    return &glyphs[old];
}

const ttf_glyph * TTFGetGlyph(u32 chr)
{
    FT_GlyphSlot slot = NULL;
    FT_UInt index;
    ttf_glyph * glyph;
    u16 * texture;
    int n, x, y;

    if (!glyph_fonts)
        return NULL;

    glyph_clock++;
    for (n = glyph_list[chr % GLYPH_LISTS]; n >= 0; n = glyphs[n].next)
    {
        if (glyphs[n].chr == chr)
        {
            glyphs[n].used = glyph_clock;
            return glyphs[n].width < 0 ? NULL : &glyphs[n];
        }
    }

    for (n = 0; n < glyph_fonts && !slot; n++)
        if ((index = FT_Get_Char_Index(glyph_font[n], chr)) != 0)
            slot = RenderGlyph(glyph_font[n], index);

    glyph = NewGlyph();
    glyph->chr = chr;
    glyph->used = glyph_clock;
    glyph->next = glyph_list[chr % GLYPH_LISTS];
    glyph_list[chr % GLYPH_LISTS] = glyph - glyphs;

    if (!slot)
    {
        glyph->width = -1;      // no font has it: don't search again
        return NULL;
    }

    texture = glyph_textures + (glyph - glyphs) * TTF_GLYPH_SIZE * TTF_GLYPH_SIZE;
    memset(texture, 0, TTF_GLYPH_SIZE * TTF_GLYPH_SIZE * 2);
    for (y = 0; y < slot->bitmap.rows && y < TTF_GLYPH_SIZE; y++)
    {
        for (x = 0; x < slot->bitmap.width && x < TTF_GLYPH_SIZE; x++)
        {
            u8 c = slot->bitmap.buffer[y * slot->bitmap.pitch + x];

            if (c)
                texture[y * TTF_GLYPH_SIZE + x] = ((c >> 4) << 12) | 0xfff;
        }
    }

    glyph->texture_off = tiny3d_TextureOffset(texture);
    glyph->width = (slot->advance.x + 31) >> 6;
    if (glyph->width < 0)
        glyph->width = 0;
    glyph->left = slot->bitmap_left;
    glyph->fy = TTF_GLYPH_SIZE - 1 - slot->bitmap_top;
    return glyph;
}
