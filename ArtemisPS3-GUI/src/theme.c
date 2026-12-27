#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <zlib.h>

#include "codes.h"
#include "common.h"
#include "theme.h"

#define THEME_FILE_MAX      (16 * 1024 * 1024)

char *theme_names[THEMES_MAX + 2] = { "Default" };
u32 text_color = 0x00000000;
int theme_dark = 0;

static int selected;

static int compare_names(const void *a, const void *b)
{
    return strcasecmp(*(char * const *) a, *(char * const *) b);
}

void theme_list(void)
{
    char path[512];
    struct dirent *entry;
    int count = 1;
    DIR *d = opendir(THEMES_PATH);

    if (!d)
        return;

    while (count <= THEMES_MAX && (entry = readdir(d)) != NULL)
    {
        if (entry->d_name[0] == '.')
            continue;
        snprintf(path, sizeof(path), THEMES_PATH "%s", entry->d_name);
        if (dir_exists(path) == SUCCESS && (theme_names[count] = strdup(entry->d_name)) != NULL)
            count++;
    }
    closedir(d);

    theme_names[count] = NULL;
    qsort(theme_names + 1, count - 1, sizeof(theme_names[0]), compare_names);
    LOG("theme: %d found", count - 1);
}

u32 theme_id(int theme)
{
    return theme ? crc32(0, (const u8 *) theme_names[theme], strlen(theme_names[theme])) : 0;
}

int theme_find(u32 id)
{
    int i;

    for (i = 1; id && theme_names[i]; i++)
        if (theme_id(i) == id)
            return i;
    return 0;
}

static u32 be32(const u8 *p)
{
    return ((u32) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

// The whole file in a new buffer, or NULL if there is none or it is too large
static u8 *read_theme_file(const char *path, u32 *size)
{
    FILE *f = fopen(path, "rb");
    u8 *data = NULL;
    long len;

    if (!f)
        return NULL;

    if (fseek(f, 0, SEEK_END) == 0 && (len = ftell(f)) > 0 && len <= THEME_FILE_MAX && fseek(f, 0, SEEK_SET) == 0
        && (data = malloc(len + 1)) != NULL)
    {
        if (fread(data, 1, len, f) == (size_t) len)
        {
            data[len] = 0;
            *size = len;
        }
        else
        {
            free(data);
            data = NULL;
        }
    }
    fclose(f);

    return data;
}

// Whether data is a complete .png file, with no damaged part; reads its size
static int png_size(const u8 *data, u32 size, u32 *width, u32 *height)
{
    u32 pos = 8, len;

    if (size < 8 + 25 || memcmp(data, "\x89PNG\r\n\x1a\n", 8) != 0 || be32(data + 8) != 13 || memcmp(data + 12, "IHDR", 4) != 0)
        return 0;

    *width = be32(data + 16);
    *height = be32(data + 20);

    while (size - pos >= 12)
    {
        len = be32(data + pos);
        if (len > size - pos - 12 || crc32(0, data + pos + 4, len + 4) != be32(data + pos + 8 + len))
            return 0;
        if (memcmp(data + pos + 4, "IEND", 4) == 0)
            return 1;
        pos += len + 12;
    }
    return 0;
}

int theme_load_image(const char *name, const void *png, u32 size, int any_size, pngData *out)
{
    char path[512];
    pngData image;
    u32 file_size, w, h, bw, bh;
    u8 *file;
    int ok;

    if (!selected)
        return 0;

    snprintf(path, sizeof(path), THEMES_PATH "%s/%s.png", theme_names[selected], name);
    file = read_theme_file(path, &file_size);
    if (!file)
        return 0;

    ok = png_size(file, file_size, &w, &h) && w > 0 && h > 0;
    if (ok && any_size)
        ok = w <= THEME_BG_WIDTH && h <= THEME_BG_HEIGHT;
    else if (ok)
        ok = png_size(png, size, &bw, &bh) && w == bw && h == bh;

    if (ok)
    {
        memset(&image, 0, sizeof(image));
        // a file decoded only in part returns no error, but no size either
        ok = pngLoadFromBuffer(file, file_size, &image) == 0 && image.bmp_out && image.width == w && image.height == h;
        if (ok)
            *out = image;
        else
            free(image.bmp_out);
    }
    free(file);

    LOG("theme: %s %s", path, ok ? "loaded" : "can't be used");
    return ok;
}

void theme_invert_image(pngData *image)
{
    u32 *pixel = image->bmp_out, *end = pixel + image->pitch / 4 * image->height;

    for (; pixel < end; pixel++)
    {
        u8 r = *pixel >> 16, g = *pixel >> 8, b = *pixel;
        u8 light = r > g ? (r > b ? r : b) : (g > b ? g : b);

        *pixel = (*pixel & 0xFF000000) | ((255 - light) * 0x010101);
    }
}

// theme.ini: "text=RRGGBB", the color of the text
static void read_ini(const char *path)
{
    u32 size;
    char *ini = (char *) read_theme_file(path, &size);
    char *line = ini;

    if (!ini)
        return;

    if (strncmp(line, "\xEF\xBB\xBF", 3) == 0)
        line += 3;

    for (line = strtok(line, "\r\n"); line; line = strtok(NULL, "\r\n"))
    {
        while (isspace((u8) *line))
            line++;
        if (strncasecmp(line, "text", 4) != 0)
            continue;
        for (line += 4; isspace((u8) *line); line++)
            ;
        if (*line != '=')
            continue;
        for (line++; isspace((u8) *line) || *line == '#'; line++)
            ;
        if (strspn(line, "0123456789ABCDEFabcdef") != 6)
            continue;

        u32 rgb = strtoul(line, NULL, 16);

        text_color = rgb << 8;
        theme_dark = ((rgb >> 16) * 30 + ((rgb >> 8) & 0xFF) * 59 + (rgb & 0xFF) * 11) / 100 >= 128;
    }
    free(ini);
}

void theme_select(int theme)
{
    char path[512];

    selected = theme;
    text_color = 0x00000000;
    theme_dark = 0;
    if (!theme)
        return;

    snprintf(path, sizeof(path), THEMES_PATH "%s/theme.ini", theme_names[theme]);
    read_ini(path);
}
