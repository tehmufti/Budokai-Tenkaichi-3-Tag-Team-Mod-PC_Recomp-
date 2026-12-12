/* "Check for Updates" of the Tag Team Mod (Mod Settings > Controls): once per start of an INSTALLED game (a folder
 * with release.json next to the engine folder; a source checkout never asks), one GET of the public GitHub
 * releases list of the native mod. Nothing but the request itself is sent: no path, name or setting; the client
 * name is generic. 3 seconds at most, in a thread of its own; no answer, an error or an unknown tag stay silent.
 * The answer is compared with the installed release.json ("beta.N"); the window (ui.cpp) then tells the player
 * and offers the release page, where the new Setup is (it updates an installation in place).
 * Never in tests: the switch BT3_TAG_UPDATE_CHECK=0, the offscreen/dummy video drivers, and no release.json.
 * BT3_TAG_UPDATE_LATEST=<beta.N> and BT3_TAG_RELEASE=<beta.N> stand for the two answers without asking. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#define TAG_UPDATE_REPO "tehmufti/Budokai-Tenkaichi-3-Tag-Team-Mod-PC_Recomp-"
#define TAG_UPDATE_URL "https://api.github.com/repos/" TAG_UPDATE_REPO "/releases?per_page=5"
const char *const kTagUpdatePage = "https://github.com/" TAG_UPDATE_REPO "/releases/latest";
#include "../../../include/battle/tag_options.h"

static SDL_AtomicInt sLatest, sBusy, sInstalled;
static int sAsked;

/* "beta.7", "v0.1.0-beta.7", "Beta .7": the number after the first "beta" (0 when there is none). */
static int beta_number(const char *s) {
    const char *p;
    for (p = s; p && *p; p++) {
        if (SDL_strncasecmp(p, "beta", 4) == 0) {
            p += 4;
            while (*p == '.' || *p == '-' || *p == ' ' || *p == '_') p++;
            return *p >= '0' && *p <= '9' ? SDL_atoi(p) : 0;
        }
    }
    return 0;
}

/* The installed release: <installation>/release.json, the engine being <installation>/engine/. */
static int installed(void) {
    const char *fake = SDL_getenv("BT3_TAG_RELEASE"), *base = SDL_GetBasePath();
    char path[1024], text[512];
    int i, n;
    if (fake) return beta_number(fake);
    if (!base) return 0;
    for (i = 0; i < 2; i++) {
        SDL_IOStream *f;
        SDL_snprintf(path, sizeof(path), "%s%srelease.json", base, i ? "../" : "");
        f = SDL_IOFromFile(path, "rb");
        if (!f) continue;
        n = (int)SDL_ReadIO(f, text, sizeof(text) - 1);
        SDL_CloseIO(f);
        text[n > 0 ? n : 0] = 0;
        {
            const char *v = SDL_strstr(text, "\"version\"");
            if (v) return beta_number(v + 9);
        }
    }
    return 0;
}

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
static int fetch(char *out, size_t size) {
    HINTERNET ses = NULL, con = NULL, req = NULL;
    DWORD got = 0, used = 0, status = 0, len = sizeof(status);
    int ok = 0;
    ses = WinHttpOpen(L"TagTeamMod-update-check", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                      WINHTTP_NO_PROXY_BYPASS, 0);
    if (ses) {
        WinHttpSetTimeouts(ses, 3000, 3000, 3000, 3000);
        con = WinHttpConnect(ses, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    }
    if (con)
        req = WinHttpOpenRequest(con, L"GET", L"/repos/tehmufti/Budokai-Tenkaichi-3-Tag-Team-Mod-PC_Recomp-/releases?per_page=5", NULL,
                                 WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (req && WinHttpSendRequest(req, L"Accept: application/vnd.github+json\r\n", (DWORD)-1, WINHTTP_NO_REQUEST_DATA,
                                  0, 0, 0) && WinHttpReceiveResponse(req, NULL)) {
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                            &status, &len, WINHTTP_NO_HEADER_INDEX);
        while (used + 1 < size && WinHttpReadData(req, out + used, (DWORD)(size - 1 - used), &got) && got) used += got;
        out[used] = 0;
        ok = status == 200 && used > 0;
    }
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    return ok;
}
#else
/* Linux: the system's curl library when it is there; without it nothing is asked. */
static int fetch(char *out, size_t size) {
    typedef void *(*init_fn)(void);
    typedef void *(*append_fn)(void *, const char *);
    typedef void (*freeall_fn)(void *);
    typedef int (*setopt_fn)(void *, int, ...);
    typedef int (*perform_fn)(void *);
    typedef void (*cleanup_fn)(void *);
    static const char *const names[] = {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so"};
    SDL_SharedObject *lib = NULL;
    void *h, *list = NULL;
    FILE *fp;
    long n = 0;
    int rc, i;
    for (i = 0; !lib && i < 3; i++) lib = SDL_LoadObject(names[i]);
    if (!lib) return 0;
    {
        init_fn init = (init_fn)SDL_LoadFunction(lib, "curl_easy_init");
        setopt_fn setopt = (setopt_fn)SDL_LoadFunction(lib, "curl_easy_setopt");
        perform_fn perform = (perform_fn)SDL_LoadFunction(lib, "curl_easy_perform");
        cleanup_fn cleanup = (cleanup_fn)SDL_LoadFunction(lib, "curl_easy_cleanup");
        append_fn append = (append_fn)SDL_LoadFunction(lib, "curl_slist_append");
        freeall_fn freeall = (freeall_fn)SDL_LoadFunction(lib, "curl_slist_free_all");
        if (!init || !setopt || !perform || !cleanup || !append || !freeall || !(h = init())) return 0;
        if (!(fp = tmpfile())) { cleanup(h); return 0; }
        list = append(NULL, "Accept: application/vnd.github+json");
        setopt(h, 10002 /* CURLOPT_URL */, TAG_UPDATE_URL);
        setopt(h, 10018 /* CURLOPT_USERAGENT */, "TagTeamMod-update-check");
        setopt(h, 10023 /* CURLOPT_HTTPHEADER */, list);
        setopt(h, 52 /* CURLOPT_FOLLOWLOCATION */, 1L);
        setopt(h, 10001 /* CURLOPT_WRITEDATA */, fp);
        setopt(h, 13 /* CURLOPT_TIMEOUT */, 3L);
        setopt(h, 78 /* CURLOPT_CONNECTTIMEOUT */, 3L);
        setopt(h, 99 /* CURLOPT_NOSIGNAL */, 1L);
        rc = perform(h);
        cleanup(h);
        freeall(list);
        if (rc == 0) {
            rewind(fp);
            n = (long)fread(out, 1, size - 1, fp);
        }
        fclose(fp);
        out[n > 0 ? n : 0] = 0;
        return rc == 0 && n > 0;
    }
}
#endif

/* The newest published beta in the answer: the largest beta number of every "tag_name" (the public list holds
   published releases only; every release of the mod is a pre-release, so /releases/latest would not do). */
static int newest(const char *answer) {
    const char *p = answer;
    int best = 0;
    while ((p = SDL_strstr(p, "\"tag_name\"")) != NULL) {
        const char *q = SDL_strchr(p + 10, '"'), *end;
        char tag[64];
        int n;
        p += 10;
        if (!q) break;
        end = SDL_strchr(q + 1, '"');
        if (!end || end - q > 48) continue;
        SDL_strlcpy(tag, q + 1, (size_t)(end - q) < sizeof(tag) ? (size_t)(end - q) : sizeof(tag));
        n = beta_number(tag);
        if (n > best && n < 1000) best = n;
    }
    return best;
}

static int SDLCALL update_thread(void *arg) {
    static char answer[65536];
    int n = 0;
    (void)arg;
    if (fetch(answer, sizeof(answer))) n = newest(answer);
    SDL_SetAtomicInt(&sLatest, n);
    fprintf(stderr, "tagteam: update check: newest beta %d, installed beta %d\n", n, SDL_GetAtomicInt(&sInstalled));
    SDL_SetAtomicInt(&sBusy, 0);
    return 0;
}

/* Once, from the first frame of the window (ui.cpp): asks when everything allows it. */
void TagUpdate_Start(void) {
    const char *fake = SDL_getenv("BT3_TAG_UPDATE_LATEST"), *env = SDL_getenv("BT3_TAG_UPDATE_CHECK");
    const char *drv = SDL_GetCurrentVideoDriver();
    SDL_Thread *t;
    if (sAsked) return;
    sAsked = 1;
    if (!SDL_getenv("BT3_TAG_TEAM")) return;
    SDL_SetAtomicInt(&sInstalled, installed());
    if (fake) { SDL_SetAtomicInt(&sLatest, beta_number(fake)); return; }
    if ((env && SDL_atoi(env) == 0) || !Port_TagOption(TAG_OPT_UPDATE_CHECK) || SDL_GetAtomicInt(&sInstalled) <= 0) return;
    if (drv && (SDL_strcmp(drv, "offscreen") == 0 || SDL_strcmp(drv, "dummy") == 0)) return;
    SDL_SetAtomicInt(&sBusy, 1);
    t = SDL_CreateThread(update_thread, "tag-update", NULL);
    if (t) SDL_DetachThread(t);
    else SDL_SetAtomicInt(&sBusy, 0);
}
/* The newer beta's number, or 0 (none, not asked, no answer yet, or the check is off). */
int TagUpdate_Newer(void) {
    int latest = SDL_GetAtomicInt(&sLatest), have = SDL_GetAtomicInt(&sInstalled);
    return latest > 0 && have > 0 && latest > have ? latest : 0;
}
int TagUpdate_Installed(void) { return SDL_GetAtomicInt(&sInstalled); }
