/* The player's guide of the Tag Team Mod: "First steps" and "How to play online" (src/menu/tag_guide.c draws it
 * in the native menu, F1 > Mod Settings shows it too). The lines are built from the current settings, so they
 * name the buttons and costs the player actually has; switched-off features are left out. English text; the
 * Spanish lookup (Port_TagText) translates each format before the values go in. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../../../include/battle/tag_options.h"
#include "../../../include/battle/tag_controls.h"
#include "../../include/tag_text.h"

enum { TAG_GUIDE_TABS = 2, TAG_GUIDE_LINES = 9 };
const char *const kTagGuideTitles[TAG_GUIDE_TABS] = {"FIRST STEPS", "HOW TO PLAY ONLINE"};

static int first_steps(int line, char *out, int size) {
    const char *menu = TagControl_Name(TagControl_MenuButton(Port_TagOption(TAG_OPT_MENU_BUTTON)));
    const char *target = TagControl_Name(Port_TagOption(TAG_OPT_TARGET_BUTTON));
    static const char *taunts[4] = {"", "Select", "Select + Up", "Select + Down"};
    switch (line) {
    case 0:
        snprintf(out, size, Port_TagText("%s at the main menu opens Modded Modes: Team Battle, Free For All, Training, "
                                         "Gauntlet, Tournament, Royal Rumble and the Online Lobby."), Port_TagText(menu));
        return 1;
    case 1:
        snprintf(out, size, Port_TagText(Port_TagOption(TAG_OPT_LOCKOFF) ?
                 "Targets: %s switches target; hold it to fly free (lock off). Flick the right stick to pick a target on screen." :
                 "Targets: %s switches target. Flick the right stick to pick a target on screen."), Port_TagText(target));
        return 1;
    case 2:
        if (!Port_TagOption(TAG_OPT_REVIVE)) return 0;
        snprintf(out, size, Port_TagText("Revive: stay in a fallen teammate's ring for %d seconds with %d blast stocks. "
                                         "Moving and blocking are allowed; an unblocked hit stops it."),
                 Port_TagOption(TAG_OPT_REVIVE_SECONDS), Port_TagOption(TAG_OPT_REVIVE_STOCKS));
        return 1;
    case 3:
        if (!Port_TagOption(TAG_OPT_TAKEOVER)) return 0;
        snprintf(out, size, Port_TagText("Takeover: after a KO press Square to control a living CPU teammate. "
                                         "%s changes who you watch."), Port_TagText(target));
        return 1;
    case 4:
        if (!Port_TagOption(TAG_OPT_FUSIONS)) return 0;
        snprintf(out, size, "%s", Port_TagText("Fusion: use your fusion move beside a teammate; a human partner accepts with R3."));
        return 1;
    case 5:
        if (!Port_TagOption(TAG_OPT_BEAM_ASSIST)) return 0;
        snprintf(out, size, "%s", Port_TagText("Beam assist: press R3 next to a teammate in a beam struggle (one blast stock)."));
        return 1;
    case 6: {
        int t = Port_TagOption(TAG_OPT_TAUNT_BUTTON);
        if (t > 0 && t < 4) snprintf(out, size, Port_TagText("Taunt: %s, while standing or moving."), Port_TagText(taunts[t]));
        else snprintf(out, size, "%s", Port_TagText("Taunt: choose a button in Mod Settings > Controls."));
        return 1;
    }
    case 7:
        snprintf(out, size, "%s", Port_TagText("Mod Settings: Modded Modes > Mod Settings, or F1 > Mod Settings. "
                                               "F1 also binds keys and controllers for each player."));
        return 1;
    case 8:
        snprintf(out, size, "%s", Port_TagText("How to Play in Modded Modes shows this guide again."));
        return 1;
    }
    return 0;
}
static int online(int line, char *out, int size) {
    static const char *const lines[TAG_GUIDE_LINES] = {
        "Everyone needs the same mod version and the same game data (the same disc imported with Setup).",
        "Host: Modded Modes > Online Lobby > Host a Room. Confirm the TCP port (7001 by default) and open the lobby.",
        "Tell your friends your address and port. Same network: your local IPv4 address. Internet: your public "
        "address, and forward that TCP port on your router.",
        "Join: Modded Modes > Online Lobby > Join a Room, then type the host's address and port. Watch a Room joins as a spectator.",
        "In the lobby everyone practices while the host picks the mode. Players choose their fighters; the others watch.",
        "Gameplay settings come from the host. HUD choices stay your own.",
        "Cannot connect? Let the game through the firewall, check the address and port, and make sure the host's lobby is open.",
        "Windows and Linux players use separate rooms. NATIVE_TAG_ONLINE.md in the game folder has the details.",
        "",
    };
    if (line < 0 || line >= TAG_GUIDE_LINES || !lines[line][0]) return 0;
    snprintf(out, size, "%s", Port_TagText(lines[line]));
    return 1;
}
/* Line `line` of page `tab` into out (game memory, as the menu passes it); 0 when that line is left out. */
int Port_TagGuideLine(int tab, int line, unsigned output, int size) {
    char *out = (char *)(uintptr_t)output;
    if (size < 1) return 0;
    out[0] = 0;
    return tab ? online(line, out, size) : first_steps(line, out, size);
}
/* The same for host code (F1). */
int TagGuide_Text(int tab, int line, char *out, int size) {
    if (size < 1) return 0;
    out[0] = 0;
    return tab ? online(line, out, size) : first_steps(line, out, size);
}
const char *Port_TagGuideTitle(int tab) { return Port_TagText(kTagGuideTitles[tab & 1]); }
