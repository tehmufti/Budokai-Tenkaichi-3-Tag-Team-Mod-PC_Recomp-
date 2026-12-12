#ifdef PORT
/* "How to Play": the player's guide as a page of the animated main menu (Modded Modes > How to Play), and once
 * by itself the first time the main menu appears after an installation (setting marker tag_guide_shown).
 * Two pages: First steps, How to play online (port/src/gs/tag_guide_text.c builds the lines). */
#include "common.h"
#include "menu/port_screen.h"
#include "sys/pad.h"

extern s32 Port_TagGuideLine(s32 tab, s32 line, u32 out, s32 size);
extern const char *Port_TagGuideTitle(s32 tab);
extern s32 Port_Setting(const char *key, s32 fallback);
extern void Port_SettingSave(const char *key, s32 value);
extern void Port_SettingsWrite(void);
extern void Port_TagMenuTrace(s32, s32, s32, s32, s32, s32);
extern char *getenv(const char *);

static s32 tab;
/* Left-aligned text in lines no wider than `width`, broken between words; returns the y under the last line. */
static f32 wrap(f32 x, f32 y, const char *text, f32 scale, f32 width, s32 style) {
    char row[320], probe[320];
    s32 n = 0, i = 0;
    row[0] = 0;
    while (text[i]) {
        s32 start = i, len;
        while (text[i] == ' ') i++;
        while (text[i] && text[i] != ' ') i++;
        len = i - start;
        if (n + len >= (s32)sizeof(row) - 1) break;
        memcpy(probe, row, n);
        memcpy(probe + n, text + start, len);
        probe[n + len] = 0;
        /* (by characters: the menu text routine draws nothing for a line much wider than its box) */
        if (n && (n + len > 84 || Ps_TextWidth(probe, scale) > width)) {
            Ps_Text(x, y, row, scale, width, style);
            y += 20 * scale / 0.62f;
            while (text[start] == ' ') start++;
            n = i - start;
            memcpy(row, text + start, n);
            row[n] = 0;
        } else {
            memcpy(row, probe, n + len + 1);
            n += len;
        }
    }
    if (n) { Ps_Text(x, y, row, scale, width, style); y += 20 * scale / 0.62f; }
    return y;
}
void TagGuide_Open(s32 page) { tab = page & 1; Port_TagMenuTrace(58, tab, 0, 0, 0, 0); }
s32 TagGuide_Tab(void) { return tab; }
/* The first main menu after an installation: 1 once (and the marker is saved), then never again. Menu tests
   and demos never see it, nor does a lobby host's mode menu. */
s32 TagGuide_FirstRun(void) {
    static s32 decided;
    if (decided) return 0;
    decided = 1;
    if (getenv("BT3_TAG_MENU_TEST") && !getenv("BT3_TAG_TEST_GUIDE")) return 0;
    if (getenv("BT3_DEMO") || Port_Setting("tag_guide_shown", 0)) return 0;
    Port_SettingSave("tag_guide_shown", 1);
    Port_SettingsWrite();
    return 1;
}
void TagGuide_Draw(void) {
    char line[320];
    s32 i;
    f32 y = 104;
    Ps_PageSet();
    Ps_SetShift(0);
    Ps_Align(1);
    Ps_Heading(174, 8, "HOW TO PLAY", 2.1f, 300, 128);
    Ps_Heading(391, 14, "TAG TEAM MOD", 0.8f, 224, 128);
    Ps_Rect(16, 64, 496, 412, Ps_Rgba(25, 18, 53, 98), Ps_Rgba(32, 17, 55, 112));
    for (i = 0; i < 2; i++) {
        u32 edge = i == tab ? Ps_Rgba(255, 214, 57, 128) : Ps_Rgba(69, 30, 92, 128);
        u32 top = i == tab ? Ps_Rgba(255, 246, 176, 128) : Ps_Rgba(165, 223, 246, 118);
        u32 bottom = i == tab ? Ps_Rgba(247, 183, 70, 128) : Ps_Rgba(83, 166, 213, 118);
        f32 x = 30 + i * 230;
        Ps_Quad(x + 7, 70, x + 222, 70, x, 94, x + 215, 94, edge, edge, edge, edge);
        Ps_Quad(x + 8, 72, x + 219, 72, x + 3, 92, x + 212, 92, top, top, bottom, bottom);
        Ps_Text(x + 111, 72, Port_TagGuideTitle(i), 0.72f, 200, i == tab ? 1 : 2);
    }
    Ps_Align(0);
    for (i = 0; i < 9; i++) {
        if (!Port_TagGuideLine(tab, i, (u32)line, sizeof(line))) continue;
        Ps_Text(26, y, "-", 0.56f, 12, 2);
        y = wrap(40, y, line, 0.56f, 446, 3) + 4;
    }
    Ps_Align(1);
    Ps_Text(256, 390, "Left / Right - other page     Cross or Triangle - close", 0.65f, 460, 2);
    Ps_Align(0);
    Ps_PromptsClear();
    Ps_Prompt(0, "Close");
    Ps_PromptsDraw();
    Ps_Align(1);
}
/* -1 closes the page. */
s32 TagGuide_Input(void) {
    u32 pressed = gPad[0].gamePressed, nav = gPad[0].gameRepeat;
    if (nav & (PADG_LEFT | PADG_RIGHT)) { tab ^= 1; Snd_PlaySe(1, 0); Port_TagMenuTrace(58, tab, 1, 0, 0, 0); return 0; }
    if (pressed & (PADG_CROSS | PADG_TRIANGLE | PADG_START)) { Snd_PlaySe(1, 2); return -1; }
    return 0;
}
#endif
