/*
 * Tag attack clip sources: whole game files for the plan player (src/battle/tag_attack_clips.c), read by the
 * game's global file id (the same numbering BtlRes_Request uses) into the game's own low memory, so that the
 * battle code can hold them by its 4-byte pointers. A file under mods/ wins, as for every game file.
 */
#include <stddef.h>
#include <stdio.h>

extern int PortGame_Partition(int id);
extern int PortGame_FileIndex(int id);
extern int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size);
extern void *Port_LowAlloc(size_t size);
extern void Port_LowFree(void *addr);

/* The whole file, or NULL (missing, empty or larger than 32 MiB). */
void *Port_TagReadFile(int id, int *size) {
    char path[1024];
    FILE *f;
    long n;
    void *data;

    *size = 0;
    if (!Port_FilePath(PortGame_Partition(id), PortGame_FileIndex(id), NULL, path, (int)sizeof(path))) return NULL;
    f = fopen(path, "rb");
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 8 || n > 32L * 1024 * 1024) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    data = Port_LowAlloc((size_t)n);
    if (data == NULL || fread(data, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        if (data != NULL) Port_LowFree(data);
        return NULL;
    }
    fclose(f);
    *size = (int)n;
    return data;
}

void *Port_TagAlloc(int size) { return size > 0 ? Port_LowAlloc((size_t)size) : NULL; }
void Port_TagFree(void *data) { if (data != NULL) Port_LowFree(data); }
