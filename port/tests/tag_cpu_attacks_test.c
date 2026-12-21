/* CPU Tag Attacks on the host: the catalogue row (include/battle/tag_options.h), its place in the settings lists, the
   three values and their Spanish rows (port/translations/tag/es.tsv).
     gcc -std=c11 -Wall -Wextra -Iinclude -Isrc/battle -o tag_cpu_attacks_test port/tests/tag_cpu_attacks_test.c &&
     ./tag_cpu_attacks_test   (run from the game tree's root) */
#include <stdio.h>
#include <string.h>
#include "battle/tag_options.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static void catalogue(void) {
    const TagOptionInfo *o = &tagOptionInfo[TAG_OPT_TAG_ATTACK_CPU];
    int i, n = 0;
    /* a new stable id appended to the catalogue: every older id keeps its number (the team chase's four rows came
       after it: TAG_OPT_TAG_CHASE ..) */
    CHECK(TAG_OPT_TAG_ATTACK_CPU == TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY + 1);
    CHECK(TAG_OPT_TAG_CHASE == TAG_OPT_TAG_ATTACK_CPU + 1 && TAG_OPT_TAG_CHASE_LARGE_HUD == TAG_OPT_ACTIVE_RAGDOLLS - 1);
    CHECK(TAG_OPT_ACTIVE_RAGDOLLS == TAG_OPT_COUNT - 1);
    CHECK(tagOptionInfo[TAG_OPT_ACTIVE_RAGDOLLS].initial == 0);
    CHECK(tagOptionInfo[TAG_OPT_ACTIVE_RAGDOLLS].group == 1);
    CHECK(!strcmp(tagOptionInfo[TAG_OPT_ACTIVE_RAGDOLLS].key, "tag_active_ragdolls"));
    CHECK(TagOption_Shown(TAG_OPT_ACTIVE_RAGDOLLS, 0) && TagOption_Shown(TAG_OPT_ACTIVE_RAGDOLLS, 1));
    CHECK(!strcmp(o->key, "tag_attack_cpu") && !strcmp(o->label, "CPU Tag Attacks"));
    /* the Tag Attacks group; On (0, the default), Answer players only (1), Off (2) */
    CHECK(o->group == 13 && !strcmp(tagOptionGroups[o->group], "Tag Attacks"));
    CHECK(o->min == 0 && o->max == 2 && o->step == 1 && o->initial == 0);
    CHECK(!TagOption_IsPresentation(TAG_OPT_TAG_ATTACK_CPU));   /* a gameplay rule (the host's in a room) */
    CHECK(TagOption_Shown(TAG_OPT_TAG_ATTACK_CPU, 0) && TagOption_Shown(TAG_OPT_TAG_ATTACK_CPU, 1));
    for (i = 0; i < TAG_OPT_COUNT; i++) if (!strcmp(tagOptionInfo[i].key, "tag_attack_cpu")) n++;
    CHECK(n == 1);
}

static void list_order(void) {
    int k, seen[TAG_OPT_COUNT] = {0}, prev = -1, first = -1, second = -1;
    /* every option listed once; only CPU Tag Attacks moves: right after the Tag Team Attacks switch */
    for (k = 0; k < TAG_OPT_COUNT; k++) {
        int id = TagOption_ListId(k);
        CHECK(id >= 0 && id < TAG_OPT_COUNT && !seen[id]);
        if (id < 0 || id >= TAG_OPT_COUNT) continue;
        seen[id] = 1;
        if (id != TAG_OPT_TAG_ATTACK_CPU) { CHECK(id > prev); prev = id; }
        if (id == TAG_OPT_TAG_ATTACKS) first = k;
        if (id == TAG_OPT_TAG_ATTACK_CPU) second = k;
    }
    CHECK(TagOption_ListId(TAG_OPT_COUNT) == -1);
    CHECK(first >= 0 && second == first + 1);
    /* on the Tag Attacks page: the master switch first, CPU Tag Attacks second */
    {
        int row = 0, page[TAG_OPT_COUNT];
        for (k = 0; k < TAG_OPT_COUNT; k++) {
            int id = TagOption_ListId(k);
            if (tagOptionInfo[id].group == 13) page[row++] = id;
        }
        CHECK(row >= 2 && page[0] == TAG_OPT_TAG_ATTACKS && page[1] == TAG_OPT_TAG_ATTACK_CPU);
    }
}

static void values(void) {
    /* On: CPUs call and answer (today); Answer players only: answer only; Off: neither */
    CHECK(TagOption_CpuCalls(0) && TagOption_CpuAnswers(0));
    CHECK(!TagOption_CpuCalls(1) && TagOption_CpuAnswers(1));
    CHECK(!TagOption_CpuCalls(2) && !TagOption_CpuAnswers(2));
}

static void spanish(void) {
    static const char *rows[][2] = {{"CPU Tag Attacks", "Ataques en equipo de la CPU"},
                                    {"Answer players only", "Solo responder a jugadores"},
                                    {"On", "Activado"}, {"Off", "Desactivado"}};
    char line[2048];
    int found[5] = {0}, i;
    FILE *f = fopen("port/translations/tag/es.tsv", "rb");
    CHECK(f != NULL);
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        char *tab = strchr(line, '\t'), *end;
        if (!tab) continue;
        *tab++ = 0;
        for (end = tab + strlen(tab); end > tab && (end[-1] == '\n' || end[-1] == '\r'); ) *--end = 0;
        for (i = 0; i < 4; i++) if (!strcmp(line, rows[i][0]) && !strcmp(tab, rows[i][1])) found[i]++;
        if (!strcmp(line, tagOptionInfo[TAG_OPT_TAG_ATTACK_CPU].help) && *tab) found[4]++;
    }
    fclose(f);
    for (i = 0; i < 5; i++) CHECK(found[i] == 1);
}

int main(void) {
    catalogue();
    list_order();
    values();
    spanish();
    printf("%s: %d checks, %d failed, %d options\n", failures ? "FAIL" : "OK", checks, failures, (int)TAG_OPT_COUNT);
    return failures ? 1 : 0;
}
