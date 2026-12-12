/* Tag attack damage settings on the host: the catalogue rows (include/battle/tag_options.h) and the rules of
   src/battle/tag_attack_damage.c (a plan's amount, the toughness flag) against the compiled plan table.
     gcc -std=c11 -Wall -Wextra -Iinclude -Isrc/battle -o tag_attack_damage_test port/tests/tag_attack_damage_test.c -lm &&
     ./tag_attack_damage_test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../src/battle/tag_plan.c"
#include "../../src/battle/tag_attack_damage.c"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

/* The settings as the game would hold them. */
static int values[TAG_OPT_COUNT];
int Port_TagOption(int option) { return option >= 0 && option < TAG_OPT_COUNT ? values[option] : 0; }
void Port_TagOptionSet(int option, int value) { if (option >= 0 && option < TAG_OPT_COUNT) values[option] = value; }
static void defaults(void) { int i; for (i = 0; i < TAG_OPT_COUNT; i++) values[i] = tagOptionInfo[i].initial; }

#define FIRST TAG_OPT_TAG_DAMAGE_DOUBLE_FINISH
#define LAST TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY
static int own_row(int id) { return id >= FIRST && id <= LAST; }

static void catalogue(void) {
    int i, k;
    const TagOptionInfo *o = &tagOptionInfo[TAG_OPT_TAG_DAMAGE_SCALING];
    CHECK((int)(sizeof(tagOptionGroups) / sizeof(tagOptionGroups[0])) == TAG_OPTION_GROUP_COUNT);
    CHECK(!strcmp(tagOptionGroups[14], "Tag Attack Damage"));
    /* same for everyone (0) by default, by enemy toughness (1) */
    CHECK(!strcmp(o->key, "tag_attack_damage_scaling") && o->group == 14 && o->min == 0 && o->max == 1 && o->initial == 0);
    CHECK(!strcmp(o->label, "Damage on Tough and Weak Enemies"));
    /* the general amount: 15000 */
    o = &tagOptionInfo[TAG_OPT_TAG_ATTACK_DAMAGE];
    CHECK(!strcmp(o->key, "tag_attack_damage") && o->min == 0 && o->max == 100000 && o->initial == 15000);
    /* one row per attack: 0 (the general amount) .. 100000 in steps of 500 */
    CHECK(LAST - FIRST + 1 == 16);
    for (i = FIRST; i <= LAST; i++) {
        o = &tagOptionInfo[i];
        CHECK(!strncmp(o->key, "tag_attack_damage_", 18) && o->key[18]);
        CHECK(o->group == 14 && o->min == 0 && o->max == 100000 && o->step == 500 && o->initial == 0);
        CHECK(o->label[0] && o->help[0]);
        CHECK(!TagOption_IsPresentation(i));
    }
    CHECK(!strcmp(tagOptionInfo[FIRST].key, "tag_attack_damage_double_finish"));
    CHECK(!strcmp(tagOptionInfo[TAG_OPT_TAG_DAMAGE_RIVALS].key, "tag_attack_damage_rivals"));
    /* only the BT4 attacks' rows depend on the disc */
    for (i = 0; i < TAG_OPT_COUNT; i++) {
        CHECK(TagOption_Shown(i, 1));
        CHECK(TagOption_Shown(i, 0) == (i != TAG_OPT_TAG_DAMAGE_BLUE_GALICK && i != TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY));
        CHECK(tagOptionInfo[i].group >= 0 && tagOptionInfo[i].group < TAG_OPTION_GROUP_COUNT);
        CHECK(tagOptionInfo[i].min <= tagOptionInfo[i].initial && tagOptionInfo[i].initial <= tagOptionInfo[i].max);
        /* the removed follow-up switch is not a setting any more, and no key is used twice */
        CHECK(strcmp(tagOptionInfo[i].key, "tag_attack_follow_up") != 0);
        for (k = 0; k < i; k++) CHECK(strcmp(tagOptionInfo[i].key, tagOptionInfo[k].key) != 0);
    }
}

static void amounts(void) {
    int i, k, used[TAG_OPT_COUNT];
    memset(used, 0, sizeof(used));
    /* defaults: every attack deals the general 15000, to every enemy alike */
    defaults();
    CHECK(TagAttackDamage_Flags() == 1);
    for (i = 0; i < TagPlan_Count(); i++) {
        int row = TagAttackDamage_Option(tagPlans[i].name);
        CHECK(TagAttackDamage_Budget(tagPlans[i].name) == 15000);
        CHECK(own_row(row));                       /* every plan has its attack's row */
        if (own_row(row)) used[row]++;
        if (row == TAG_OPT_TAG_DAMAGE_BLUE_GALICK || row == TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY) CHECK(tagPlans[i].bt4);   /* the hidden rows are BT4 attacks' */
    }
    for (i = FIRST; i <= LAST; i++) CHECK(used[i] >= 1);   /* and every row an attack */
    CHECK(TagAttackDamage_Option("no_such_plan") == -1 && TagAttackDamage_Option(0) == -1);
    CHECK(TagAttackDamage_Budget("no_such_plan") == 15000);
    /* both dash orders of an attack, and a disc's own version of it, share one row */
    CHECK(TagAttackDamage_Option("mixed_ki_lead") == TagAttackDamage_Option("mixed_ki_partner"));
    CHECK(TagAttackDamage_Option("early_goku_piccolo") == TagAttackDamage_Option("early_goku_piccolo_piccolo_lead"));
    CHECK(TagAttackDamage_Option("father_son_kamehameha") == TagAttackDamage_Option("father_son_kamehameha_goku_lead"));
    CHECK(TagAttackDamage_Option("gohan_krillin") == TagAttackDamage_Option("gohan_krillin_krillin_lead"));
    CHECK(TagAttackDamage_Option("accel_dance") == TagAttackDamage_Option("accel_dance_18_lead"));
    CHECK(TagAttackDamage_Option("team_spirit_bomb") == TagAttackDamage_Option("team_spirit_bomb_partner_lead"));
    CHECK(TagAttackDamage_Option("goten_trunks") == TagAttackDamage_Option("gotenks_fusion"));
    CHECK(TagAttackDamage_Option("gotenks_fusion") == TagAttackDamage_Option("gotenks_fusion_trunks_lead"));
    CHECK(TagAttackDamage_Option("ssj3_ssj2_assault") == TagAttackDamage_Option("ssj3_ssj2_assault_goku_lead"));
    CHECK(TagAttackDamage_Option("father_son_galick") == TagAttackDamage_Option("bt4_super_galick_pair"));
    CHECK(TagAttackDamage_Option("two_ki") == TAG_OPT_TAG_DAMAGE_DOUBLE_FINISH);
    CHECK(TagAttackDamage_Option("two_melee") == TAG_OPT_TAG_DAMAGE_DOUBLE_TROUBLE);
    CHECK(TagAttackDamage_Option("ssj4_final") == TAG_OPT_TAG_DAMAGE_FINAL_SHINE);
    CHECK(TagAttackDamage_Option("final_kamehameha") != TagAttackDamage_Option("bt4_blue_galick_kamehameha"));
    CHECK(TagAttackDamage_Option("ssg_relay") == TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY);
    /* an attack's own amount beats the general one, for that attack only */
    for (k = FIRST; k <= LAST; k++) {
        defaults();
        values[TAG_OPT_TAG_ATTACK_DAMAGE] = 12000;
        values[k] = 20500;
        for (i = 0; i < TagPlan_Count(); i++)
            CHECK(TagAttackDamage_Budget(tagPlans[i].name) == (TagAttackDamage_Option(tagPlans[i].name) == k ? 20500 : 12000));
    }
    /* 0 is "the general amount", whatever that is (0 too: the general row still allows no damage) */
    defaults();
    values[TAG_OPT_TAG_ATTACK_DAMAGE] = 0;
    CHECK(TagAttackDamage_Budget("two_ki") == 0);
    values[TAG_OPT_TAG_DAMAGE_DOUBLE_FINISH] = 500;
    CHECK(TagAttackDamage_Budget("two_ki") == 500 && TagAttackDamage_Budget("two_melee") == 0);
}

static void toughness(void) {
    /* same for everyone: the no-defense bit (1) joins the damage flags; by enemy toughness: it does not */
    defaults();
    CHECK(TagAttackDamage_Flags() == 1);
    values[TAG_OPT_TAG_DAMAGE_SCALING] = 1;
    CHECK(TagAttackDamage_Flags() == 0);
    CHECK(TagAttackDamage_Budget("two_ki") == 15000);   /* the amount itself does not depend on the choice */
    values[TAG_OPT_TAG_DAMAGE_SCALING] = 0;
    CHECK(TagAttackDamage_Flags() == 1);
}

int main(void) {
    catalogue();
    amounts();
    toughness();
    printf("%s: %d checks, %d failed, %d plans, %d options\n", failures ? "FAIL" : "OK", checks, failures, TagPlan_Count(),
           (int)TAG_OPT_COUNT);
    return failures ? 1 : 0;
}
