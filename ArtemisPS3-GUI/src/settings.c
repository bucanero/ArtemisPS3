/*
 * The GUI's settings as PS3 save data (settings.h), with the save data
 * utility's auto load/save: no dialogs, the current user's save folder.
 *
 * Adapted from Apollo Save Tool's save_util.c (which follows KaKaRoTo's
 * PSL1GHT save data sample).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/thread.h>
#include <sys/memory.h>
#include <sysutil/save.h>

#include "settings.h"
#include "codes.h"

#define SAVE_FOLDER         "ARTPS3001-SETTINGS"    // upper case, starts with the title ID
#define SAVE_FILENAME       "SETTINGS"
#define SAVE_TITLE          "Artemis PS3"
#define SAVE_SUBTITLE       "Settings"
#define SAVE_DETAIL         "Artemis PS3 cheat system settings"

// The utility lists the folder's files into this buffer: the icon and the data
#define MAX_DIRECTORIES     1
#define MAX_FILES           4
#define LIST_BUFFER_SIZE    (MAX_FILES * sizeof(sysSaveFileStatus))
#define CONTAINER_SIZE      (5 * 1024 * 1024)

#define THREAD_STACK_SIZE   (16 * 1024)
#define THREAD_PRIORITY     1000

enum { STEP_ICON, STEP_DATA, STEP_DONE };

static struct
{
    int saving;
    int step;
    artemis_settings_t data;    // what is written, or what was read
    u64 data_size;              // the file's size (loading)
    s32 result;
} job;

static sys_ppu_thread_t job_thread;
static volatile int job_running;

// The save's icon (320x176 PNG), built in from data/save_icon.png
extern const uint8_t save_icon_png[];
extern const uint32_t save_icon_png_size;

static void status_cb(sysSaveCallbackResult *result, sysSaveStatusIn *in, sysSaveStatusOut *out)
{
    int i;

    result->result = SYS_SAVE_CALLBACK_RESULT_CONTINUE;
    out->setParam = &in->getParam;

    if (!job.saving)
    {
        // never let the utility delete anything when loading
        out->recreateMode = SYS_SAVE_RECREATE_MODE_OVERWRITE_NOT_CORRUPTED;
        job.step = STEP_DATA;
        job.data_size = 0;
        for (i = 0; i < in->numFiles; i++)
            if (in->fileList[i].fileType == SYS_SAVE_FILETYPE_STANDARD_FILE &&
                strcmp(in->fileList[i].filename, SAVE_FILENAME) == 0)
                job.data_size = in->fileList[i].fileSize;

        if (job.data_size != sizeof(artemis_settings_t))
        {
            LOG("settings: no usable %s (size %lu)", SAVE_FILENAME, job.data_size);
            result->result = SYS_SAVE_CALLBACK_RESULT_CORRUPTED;
        }
        return;
    }

    out->recreateMode = SYS_SAVE_RECREATE_MODE_DELETE;
    job.step = STEP_ICON;

    // the settings are tiny: room for the icon and the system file is enough
    if ((in->freeSpaceKB + in->sizeKB) < (64 + in->systemSizeKB))
    {
        result->result = SYS_SAVE_CALLBACK_RESULT_NO_SPACE_LEFT;
        result->missingSpaceKB = (64 + in->systemSizeKB) - (in->freeSpaceKB + in->sizeKB);
        return;
    }

    strncpy(in->getParam.title, SAVE_TITLE, SYS_SAVE_MAX_TITLE);
    strncpy(in->getParam.subtitle, SAVE_SUBTITLE, SYS_SAVE_MAX_SUBTITLE);
    strncpy(in->getParam.detail, SAVE_DETAIL, SYS_SAVE_MAX_DETAIL);
}

static void file_cb(sysSaveCallbackResult *result, sysSaveFileIn *in, sysSaveFileOut *out)
{
    memset(out, 0, sizeof(sysSaveFileOut));
    result->result = SYS_SAVE_CALLBACK_RESULT_CONTINUE;

    switch (job.step)
    {
    case STEP_ICON:
        out->fileOperation = SYS_SAVE_FILE_OPERATION_WRITE;
        out->fileType = SYS_SAVE_FILETYPE_CONTENT_ICON0;
        out->size = save_icon_png_size;
        out->bufferSize = save_icon_png_size;
        out->buffer = (void *) save_icon_png;
        result->incrementProgress = 50;
        job.step = STEP_DATA;
        break;

    case STEP_DATA:
        out->fileOperation = job.saving ? SYS_SAVE_FILE_OPERATION_WRITE : SYS_SAVE_FILE_OPERATION_READ;
        out->filename = SAVE_FILENAME;
        out->fileType = SYS_SAVE_FILETYPE_STANDARD_FILE;
        out->size = sizeof(artemis_settings_t);
        out->bufferSize = sizeof(artemis_settings_t);
        out->buffer = &job.data;
        result->incrementProgress = 100;
        job.step = STEP_DONE;
        break;

    default:
        result->result = SYS_SAVE_CALLBACK_RESULT_DONE;
        if (!job.saving && in->previousOperationResultSize != sizeof(artemis_settings_t))
        {
            LOG("settings: read %u bytes", in->previousOperationResultSize);
            result->result = SYS_SAVE_CALLBACK_RESULT_CORRUPTED;
        }
        break;
    }
}

static void job_main(void *unused)
{
    sysSaveBufferSettings list;
    sys_mem_container_t container;

    job.result = -1;
    memset(&list, 0, sizeof(list));
    list.maxDirectories = MAX_DIRECTORIES;
    list.maxFiles = MAX_FILES;
    list.bufferSize = LIST_BUFFER_SIZE;
    list.buffer = malloc(list.bufferSize);

    if (list.buffer && sysMemContainerCreate(&container, CONTAINER_SIZE) == 0)
    {
        if (job.saving)
            job.result = sysSaveAutoSave2(SYS_SAVE_CURRENT_VERSION, SAVE_FOLDER, SYS_SAVE_ERROR_DIALOG_NONE,
                                          &list, status_cb, file_cb, container, NULL);
        else
            job.result = sysSaveAutoLoad2(SYS_SAVE_CURRENT_VERSION, SAVE_FOLDER, SYS_SAVE_ERROR_DIALOG_NONE,
                                          &list, status_cb, file_cb, container, NULL);
        sysMemContainerDestroy(container);
    }
    else
        LOG("settings: no memory for the save data utility");

    LOG("settings: %s returned 0x%X", job.saving ? "sysSaveAutoSave2" : "sysSaveAutoLoad2", job.result);
    free(list.buffer);
    job_running = 0;
    sysThreadExit(0);
}

static int start_job(int saving)
{
    if (job_running)
        return -1;
    job.saving = saving;
    job_running = 1;
    if (sysThreadCreate(&job_thread, job_main, NULL, THREAD_PRIORITY, THREAD_STACK_SIZE, 0, "settings") != 0)
    {
        job_running = 0;
        return -1;
    }
    return 0;
}

void settings_wait(void)
{
    while (job_running)
        usleep(10 * 1000);
}

int settings_load(artemis_settings_t *s)
{
    settings_wait();
    memset(&job.data, 0, sizeof(job.data));
    if (start_job(0) != 0)
        return -1;
    settings_wait();

    if (job.result != 0 ||
        memcmp(job.data.magic, ARTEMIS_SETTINGS_MAGIC, sizeof(job.data.magic)) != 0 ||
        job.data.version != ARTEMIS_SETTINGS_VERSION || job.data.size != sizeof(artemis_settings_t))
    {
        LOG("settings: none saved, using the defaults");
        return -1;
    }
    *s = job.data;
    return 0;
}

int settings_save(const artemis_settings_t *s)
{
    settings_wait();            // one save at a time; job.data is in use until then
    job.data = *s;
    memcpy(job.data.magic, ARTEMIS_SETTINGS_MAGIC, sizeof(job.data.magic));
    job.data.version = ARTEMIS_SETTINGS_VERSION;
    job.data.size = sizeof(artemis_settings_t);
    return start_job(1);
}
