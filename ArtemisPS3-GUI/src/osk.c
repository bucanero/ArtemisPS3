/*
 * Text input with the PS3's on-screen keyboard.  Text is UTF-8, or only ASCII:
 * what the cheat codes use.
 */
#include <stdint.h>
#include <string.h>
#include <sys/memory.h>
#include <sysutil/osk.h>
#include <sysutil/sysutil.h>
#include <tiny3d.h>

#include "codes.h"

#define CONTAINER_SIZE      (8 * 1024 * 1024)

static volatile int osk_done, osk_canceled, osk_unloaded;

static void osk_event(u64 status, u64 param, void *userdata)
{
    switch ((u32) status)
    {
    case SYSUTIL_OSK_INPUT_CANCELED:
        osk_canceled = 1;
        break;
    case SYSUTIL_OSK_DONE:
        osk_done = 1;
        break;
    case SYSUTIL_OSK_UNLOADED:
        osk_unloaded = 1;
        break;
    }
}

static void to_utf16(const char *in, uint16_t *out, int size)
{
    const unsigned char *s = (const unsigned char *) in;

    while (*s && size > 2)
    {
        int more = *s >= 0xF0 && *s < 0xF5 ? 3 : *s >= 0xE0 && *s < 0xF0 ? 2 : *s >= 0xC2 && *s < 0xE0 ? 1 : 0, i;
        uint32_t c = more ? *s & (0x3F >> more) : *s;

        for (i = 1; i <= more && (s[i] & 0xC0) == 0x80; i++)
            c = (c << 6) | (s[i] & 0x3F);
        if (i <= more)          // not UTF-8: a Latin-1 character, as libfont shows it
        {
            c = *s;
            more = 0;
        }
        s += more + 1;
        if (c >= 0x10000)
        {
            *out++ = 0xD800 + ((c - 0x10000) >> 10);
            c = 0xDC00 + ((c - 0x10000) & 0x3FF);
            size--;
        }
        *out++ = (uint16_t) c;
        size--;
    }
    *out = 0;
}

// Returns 0 if it can't be used or doesn't fit.
static int to_utf8(const uint16_t *in, char *out, int size)
{
    for (; *in; in++)
    {
        uint32_t c = *in;
        int more, i;

        if (c >= 0xD800 && c < 0xDC00 && in[1] >= 0xDC00 && in[1] < 0xE000)
            c = 0x10000 + ((c - 0xD800) << 10) + (*++in - 0xDC00);
        if (c < ' ' || c == 0x7F || (c >= 0xD800 && c < 0xE000))
            return 0;
        more = c >= 0x10000 ? 3 : c >= 0x800 ? 2 : c >= 0x80 ? 1 : 0;
        if ((size -= more + 1) < 1)
            return 0;
        *out++ = (char) (more ? (0xFF00 >> (more + 1)) | (c >> (6 * more)) : c);
        for (i = more - 1; i >= 0; i--)
            *out++ = (char) (0x80 | ((c >> (6 * i)) & 0x3F));
    }
    *out = 0;
    return 1;
}

// Full width letters and digits become plain ones.  Returns 0 if other
// characters are left.
static int from_utf16(const uint16_t *in, char *out, int size)
{
    for (; *in && --size > 0; in++)
    {
        uint16_t c = *in;

        if (c >= 0xFF01 && c <= 0xFF5E)
            c -= 0xFEE0;
        else if (c == 0x3000)
            c = ' ';
        if (c < ' ' || c > '~')
            return 0;
        *out++ = (char) c;
    }
    *out = 0;
    return 1;
}

/*
 * Edits text (size bytes with its end, up to OSK_TEXT_MAX) with the keyboard.
 * any_language: UTF-8, with the console's languages; else ASCII, in English.
 * Returns OSK_TEXT_OK, OSK_TEXT_CANCELED, or OSK_TEXT_ERROR: no keyboard, or
 * characters that can't be used (text is left as it was, unless OK).
 */
int osk_edit_text(const char *title, char *text, int size, int any_language)
{
    static uint16_t title16[128], start16[OSK_TEXT_MAX], out16[OSK_TEXT_MAX + 1];
    oskCallbackReturnParam out;
    oskInputFieldInfo field;
    oskParam param;
    sys_mem_container_t container;
    int unloading = 0;

    if (size > OSK_TEXT_MAX)
        size = OSK_TEXT_MAX;
    if (sysMemContainerCreate(&container, CONTAINER_SIZE) != 0)
    {
        LOG("osk: no memory");
        return OSK_TEXT_ERROR;
    }

    to_utf16(title, title16, sizeof(title16) / sizeof(title16[0]));
    to_utf16(text, start16, OSK_TEXT_MAX);
    memset(out16, 0, sizeof(out16));

    memset(&field, 0, sizeof(field));
    field.message = title16;
    field.startText = start16;
    field.maxLength = size - 1;

    memset(&out, 0, sizeof(out));
    out.res = OSK_NO_TEXT;
    out.len = OSK_TEXT_MAX;
    out.str = out16;

    memset(&param, 0, sizeof(param));
    param.allowedPanels = OSK_PANEL_TYPE_ALPHABET | OSK_PANEL_TYPE_NUMERAL | OSK_PANEL_TYPE_ENGLISH;
    param.firstViewPanel = OSK_PANEL_TYPE_ALPHABET;
    if (any_language)
    {
        param.allowedPanels = OSK_PANEL_TYPE_DEFAULT;
        param.firstViewPanel = OSK_PANEL_TYPE_DEFAULT;
    }
    param.prohibitFlags = OSK_PROHIBIT_RETURN;

    osk_done = osk_canceled = osk_unloaded = 0;
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT1, osk_event, NULL);
    oskSetKeyLayoutOption(OSK_10KEY_PANEL | OSK_FULLKEY_PANEL);
    if (!any_language)
        oskAddSupportLanguage(param.allowedPanels);
    oskSetLayoutMode(OSK_LAYOUTMODE_HORIZONTAL_ALIGN_CENTER | OSK_LAYOUTMODE_VERTICAL_ALIGN_CENTER);
    oskSetInitialInputDevice(OSK_DEVICE_PAD);

    s32 ret = oskLoadAsync(container, &param, &field);
    if (ret != 0)
    {
        LOG("osk: oskLoadAsync returned 0x%X", ret);
        sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT1);
        sysMemContainerDestroy(container);
        return OSK_TEXT_ERROR;
    }

    while (!osk_unloaded)
    {
        if (!unloading && (osk_done || osk_canceled))
        {
            if (osk_canceled)
                oskAbort();
            oskUnloadAsync(&out);
            unloading = 1;
        }
        tiny3d_Flip();          // runs the callbacks too
    }

    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT1);
    sysMemContainerDestroy(container);

    LOG("osk: result %d, canceled %d", out.res, osk_canceled);
    if (osk_canceled || out.res == OSK_CANCELED || out.res == OSK_ABORT)
        return OSK_TEXT_CANCELED;
    if (out.res == OSK_NO_TEXT)
        out16[0] = 0;
    else if (out.res != OSK_OK)
        return OSK_TEXT_ERROR;

    char result[OSK_TEXT_MAX];
    if (!(any_language ? to_utf8(out16, result, size) : from_utf16(out16, result, size)))
        return OSK_TEXT_ERROR;
    strcpy(text, result);
    return OSK_TEXT_OK;
}
