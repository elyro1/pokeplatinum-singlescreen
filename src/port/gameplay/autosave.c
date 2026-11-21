#include "port/gameplay/autosave.h"
#include "port/assets/file_commit.h"
#include "port/config/sim_config_prj.h"
#include "port/gameplay/run_config.h"

#include "constants/field/map_load.h"
#include "constants/player_avatar.h"
#include "field/field_system.h"
#include "overlay005/save_info_window.h"

#include "comm_manager.h"
#include "screen_fade.h"
#include "system_flags.h"
#include "vars_flags.h"

#include <SDL2/SDL.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef _WIN32
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#endif

#define AUTOSAVE_LIMIT 10

static struct timespec sLastAttempt;

void PC_AutosaveReset(void)
{
    clock_gettime(CLOCK_MONOTONIC, &sLastAttempt);
}

static BOOL Autosave_IsSafe(FieldSystem *fieldSystem)
{
    if (!fieldSystem->processManager->parent || fieldSystem->processManager->child
        || fieldSystem->processManager->pause || fieldSystem->processManager->kill
        || !fieldSystem->runningFieldMap || fieldSystem->task
        || fieldSystem->mapLoadType != MAP_LOAD_TYPE_OVERWORLD
        || !fieldSystem->unk_04 || !fieldSystem->mapObjMan || !fieldSystem->playerAvatar
        || fieldSystem->saveData->state.locked || !IsScreenFadeDone()
        || CommManager_IsInitializedNotPoketch()) {
        return FALSE;
    }

    VarsFlags *flags = SaveData_GetVarsFlags(fieldSystem->saveData);
    if (SystemFlag_CheckSafariGameActive(flags) || SystemFlag_CheckInPalPark(flags)) {
        return FALSE;
    }

    // Include tile boundaries during continuous walking, but never forced movement.
    int state = PlayerAvatar_GetPlayerMoveState(fieldSystem->playerAvatar);
    return (state == PLAYER_MOVE_STATE_NONE || state == PLAYER_MOVE_STATE_END)
        && !PlayerAvatar_CheckForcedMovement(fieldSystem->playerAvatar);
}

static BOOL Autosave_Copy(FILE *source, FILE *target)
{
    unsigned char buffer[4096];
    size_t size;
    while ((size = fread(buffer, 1, sizeof(buffer), source)) != 0) {
        if (fwrite(buffer, 1, size, target) != size) return FALSE;
    }
    return !ferror(source);
}

// Only our complete archive filenames participate in retention. Other slots,
// temporary files and unrelated files in autosave/ are left alone.
static BOOL Autosave_ParseName(const char *name, const char *base, char *stamp, unsigned *serial)
{
    size_t prefix = strlen(base);
    if (strncmp(name, base, prefix) != 0 || name[prefix] != '.') return FALSE;
    unsigned year, month, day, hour, minute, second;
    int end = 0;
    const char *suffix = name + prefix + 1;
    if (sscanf(suffix, "%4u-%2u-%2u_%2u-%2u-%2u-%u.bak%n",
            &year, &month, &day, &hour, &minute, &second, serial, &end) != 7
        || end == 0 || suffix[end] != '\0' || end < 25) {
        return FALSE;
    }
    memcpy(stamp, suffix, 19);
    stamp[19] = '\0';
    return TRUE;
}

static BOOL Autosave_Archive(const char *temporary, const char *directory, const char *base, char *backup, size_t capacity)
{
    BOOL ok = FALSE;
    BOOL reserved = FALSE;
    time_t now = time(NULL);
    struct tm local;
    char stamp[32];
    if (!localtime_r(&now, &local)
        || !strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local)) goto cleanup;

    DIR *dir = opendir(directory);
    if (!dir) goto cleanup;
    // Continue after the largest existing suffix, even after retention removed
    // an earlier suffix or the process restarted within the same second.
    unsigned next = 0;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        char existingStamp[20];
        unsigned serial;
        if (Autosave_ParseName(entry->d_name, base, existingStamp, &serial)
            && strcmp(stamp, existingStamp) == 0 && serial >= next) {
            if (serial >= 9999) {
                closedir(dir);
                goto cleanup;
            }
            next = serial + 1;
        }
    }
    closedir(dir);

    for (unsigned i = next; i < 10000; i++) {
        int length = snprintf(backup, capacity, "%s/%s.%s-%04u.bak", directory, base, stamp, i);
        if (length < 0 || (size_t)length >= capacity) break;
        FILE *target = fopen(backup, "wbx");
        if (!target) {
            if (errno == EEXIST) continue;
            break;
        }
        reserved = TRUE;
        // Publish the completed snapshot atomically, replacing only our own
        // reserved archive name, never the normal slot file. The run sidecar
        // goes first so a published archive always has its own.
        if (fclose(target) == 0) ok = RunConfig_MoveSidecar(temporary, backup) && PC_FileReplace(temporary, backup);
        break;
    }
cleanup:
    if (!ok && backup[0]) {
        RunConfig_RemoveSidecar(backup);
        if (reserved) remove(backup);
        backup[0] = '\0';
    }
    return ok;
}

static BOOL Autosave_Prune(const char *directory, const char *base, size_t capacity)
{
    char *oldest = malloc(capacity);
    char *candidate = malloc(capacity);
    BOOL ok = FALSE;
    if (!oldest || !candidate) goto cleanup;
    for (;;) {
        DIR *dir = opendir(directory);
        if (!dir) goto cleanup;
        unsigned count = 0, oldestSerial = 0;
        time_t oldestTime = 0;
        char oldestStamp[20] = "";
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            char stamp[20];
            unsigned serial;
            if (!Autosave_ParseName(entry->d_name, base, stamp, &serial)) continue;
            int length = snprintf(candidate, capacity, "%s/%s", directory, entry->d_name);
            struct stat info;
            if (length < 0 || (size_t)length >= capacity || stat(candidate, &info) != 0
                || !S_ISREG(info.st_mode)) continue;
            // Order by archive write time, then filename and numeric suffix
            // for deterministic ordering within the same second.
            int order = strcmp(stamp, oldestStamp);
            if (count == 0 || info.st_mtime < oldestTime
                || (info.st_mtime == oldestTime && (order < 0 || (order == 0 && serial < oldestSerial)))) {
                strcpy(oldest, candidate);
                oldestTime = info.st_mtime;
                strcpy(oldestStamp, stamp);
                oldestSerial = serial;
            }
            count++;
        }
        closedir(dir);
        if (count <= AUTOSAVE_LIMIT) {
            ok = TRUE;
            break;
        }
        if (remove(oldest) != 0) break;
        RunConfig_RemoveSidecar(oldest);
    }
cleanup:
    free(candidate);
    free(oldest);
    return ok;
}

// Everything a commit needs, owned by the worker once handed over. The game
// thread only builds the temporary file; durability and retention run off it.
typedef struct AutosaveJob {
    char *path;
    char *base;
    char *directory;
    char *temporary;
    char *backup;
    size_t capacity;
} AutosaveJob;

static SDL_Thread *sWorker;
static SDL_atomic_t sWorkerDone;

static char *Autosave_Dup(const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

static void AutosaveJob_Free(AutosaveJob *job)
{
    if (!job) return;
    free(job->backup);
    free(job->temporary);
    free(job->directory);
    free(job->base);
    free(job->path);
    free(job);
}

// fsync of the temporary file and the archive rename; at worst tens of ms,
// which is why this runs on its own thread.
static int SDLCALL Autosave_Commit(void *data)
{
    AutosaveJob *job = data;
    FILE *target = fopen(job->temporary, "rb+");
    BOOL ok = target != NULL;
    if (target) {
        if (!PC_FileSync(target)) ok = FALSE;
        if (fclose(target) != 0) ok = FALSE;
    }
    if (ok) ok = Autosave_Archive(job->temporary, job->directory, job->base, job->backup, job->capacity);
    if (ok) {
        fprintf(stderr, "[autosave] Saved %s\n", job->backup);
        if (!Autosave_Prune(job->directory, job->base, job->capacity)) {
            fprintf(stderr, "[autosave] Could not remove oldest archives for %s\n", job->path);
        }
    } else {
        fprintf(stderr, "[autosave] Failed; previous save preserved\n");
    }
    remove(job->temporary);
    RunConfig_RemoveSidecar(job->temporary);
    AutosaveJob_Free(job);
    SDL_AtomicSet(&sWorkerDone, 1);
    return ok;
}

// Joins a finished commit. With wait, blocks until a running one is done.
static BOOL Autosave_Reap(BOOL wait)
{
    if (!sWorker) return TRUE;
    if (!wait && !SDL_AtomicGet(&sWorkerDone)) return FALSE;
    SDL_WaitThread(sWorker, NULL);
    sWorker = NULL;
    return TRUE;
}

// exit() comes from the render thread when the window closes; let a running
// commit finish so its temporary file is published or removed.
static void Autosave_WaitAtExit(void)
{
    Autosave_Reap(TRUE);
}

static BOOL Autosave_Write(FieldSystem *fieldSystem)
{
    const char *path = CARD_PortSavePath;
    const char *base = strrchr(path, '/');
#ifdef _WIN32
    const char *backslash = strrchr(path, '\\');
    if (backslash && (!base || backslash > base)) base = backslash;
#endif
    base = base ? base + 1 : path;
    size_t capacity = strlen(path) + 100;
    AutosaveJob *job = calloc(1, sizeof(*job));
    SaveData *snapshot = malloc(sizeof(*snapshot));
    BOOL ok = FALSE;
    BOOL saved = FALSE;
    BOOL created = FALSE;
    if (!job || !snapshot) goto cleanup;
    job->capacity = capacity;
    job->path = Autosave_Dup(path);
    job->base = Autosave_Dup(base);
    job->directory = malloc(capacity);
    job->temporary = malloc(capacity);
    job->backup = calloc(capacity, 1);
    if (!job->path || !job->base || !job->directory || !job->temporary || !job->backup) goto cleanup;
    memcpy(snapshot, fieldSystem->saveData, sizeof(*snapshot));
    snprintf(job->directory, capacity, "%.*sautosave", (int)(base - path), path);
#ifdef _WIN32
    int result = _mkdir(job->directory);
#else
    int result = mkdir(job->directory, 0700);
#endif
    if (result != 0 && errno != EEXIST) goto cleanup;

    snprintf(job->temporary, capacity, "%s/%s.autosave-XXXXXX", job->directory, base);
    int fd = mkstemp(job->temporary);
    if (fd < 0) goto cleanup;
    created = TRUE;
#ifdef _WIN32
    _setmode(fd, _O_BINARY);
#endif
    FILE *target = fdopen(fd, "wb");
    if (!target) {
        close(fd);
        goto cleanup;
    }
    FILE *source = fopen(path, "rb");
    ok = source != NULL || errno == ENOENT;
    if (source) {
        ok = Autosave_Copy(source, target);
        if (fclose(source) != 0) ok = FALSE;
    }
    if (fclose(target) != 0) ok = FALSE;
    if (!ok) goto cleanup;

    // The normal save updates objects, location, Poketch and save counters.
    // Restore live data afterwards so its counters, block offsets and dirty
    // state continue to describe the normal slot, even after a successful autosave.
    CARD_PortSavePath = job->temporary;
    RunConfig_SetSaveAlias(job->temporary);
    saved = TRUE;
    ok = FieldSystem_Save(fieldSystem);
    RunConfig_SetSaveAlias(NULL);
    CARD_PortSavePath = path;
    if (!ok) goto cleanup;

    static BOOL registered;
    if (!registered) registered = atexit(Autosave_WaitAtExit) == 0;
    SDL_AtomicSet(&sWorkerDone, 0);
    sWorker = SDL_CreateThread(Autosave_Commit, "autosave", job);
    if (sWorker) {
        job = NULL;
    } else {
        // No thread: commit here rather than lose the snapshot. It reports
        // its own outcome.
        Autosave_Commit(job);
        job = NULL;
        created = FALSE;
    }

cleanup:
    if (saved) memcpy(fieldSystem->saveData, snapshot, sizeof(*snapshot));
    if (job && created) {
        remove(job->temporary);
        RunConfig_RemoveSidecar(job->temporary);
    }
    AutosaveJob_Free(job);
    free(snapshot);
    return ok;
}

void PC_AutosaveUpdate(FieldSystem *fieldSystem)
{
    if (!SIM_Config_prj_GetConfig()->autosave) return;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return;
    double elapsed = (double)(now.tv_sec - sLastAttempt.tv_sec)
        + (double)(now.tv_nsec - sLastAttempt.tv_nsec) / 1000000000.0;
    // A slow disk may still be committing the last one; try again next frame.
    if (elapsed < 120.0 || !Autosave_Reap(FALSE) || !Autosave_IsSafe(fieldSystem)) return;
    sLastAttempt = now;
    if (!Autosave_Write(fieldSystem)) {
        fprintf(stderr, "[autosave] Failed; previous save preserved\n");
    }
}
