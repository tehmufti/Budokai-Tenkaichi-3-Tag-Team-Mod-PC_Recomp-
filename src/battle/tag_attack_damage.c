/* Tag attack damage settings (settings group "Tag Attack Damage"): the amount of each attack and whether the
   enemy's toughness counts. tag_attack.c asks here when a scene sets its budget and for every portion it pays.
   Nothing here touches a fighter. Also built on the host by port/tests/tag_attack_damage_test.c. */
#ifdef PORT
#include "common.h"
#endif
#include <string.h>
#include "types.h"
#include "battle/tag_options.h"

/* Plan -> the attack whose amount it uses. Both dash orders of an attack, and a disc's own version of it, share
   one row of the settings page. A plan without a row here uses the general amount. */
static const struct { const char *plan; s32 option; } damageRows[] = {
    {"two_ki", TAG_OPT_TAG_DAMAGE_DOUBLE_FINISH},
    {"mixed_ki_lead", TAG_OPT_TAG_DAMAGE_LAUNCH_AND_BLAST},
    {"mixed_ki_partner", TAG_OPT_TAG_DAMAGE_LAUNCH_AND_BLAST},
    {"two_melee", TAG_OPT_TAG_DAMAGE_DOUBLE_TROUBLE},
    {"early_goku_piccolo", TAG_OPT_TAG_DAMAGE_SPECIAL_BEAM_CANNON},
    {"early_goku_piccolo_piccolo_lead", TAG_OPT_TAG_DAMAGE_SPECIAL_BEAM_CANNON},
    {"father_son_kamehameha", TAG_OPT_TAG_DAMAGE_FATHER_SON_KAMEHAMEHA},
    {"father_son_kamehameha_goku_lead", TAG_OPT_TAG_DAMAGE_FATHER_SON_KAMEHAMEHA},
    {"gohan_krillin", TAG_OPT_TAG_DAMAGE_GOHAN_KRILLIN},
    {"gohan_krillin_krillin_lead", TAG_OPT_TAG_DAMAGE_GOHAN_KRILLIN},
    {"ssj4_final", TAG_OPT_TAG_DAMAGE_FINAL_SHINE},
    {"final_kamehameha", TAG_OPT_TAG_DAMAGE_FINAL_KAMEHAMEHA},
    {"father_son_galick", TAG_OPT_TAG_DAMAGE_FATHER_SON_GALICK},
    {"bt4_super_galick_pair", TAG_OPT_TAG_DAMAGE_FATHER_SON_GALICK},
    {"accel_dance", TAG_OPT_TAG_DAMAGE_ACCEL_DANCE},
    {"accel_dance_18_lead", TAG_OPT_TAG_DAMAGE_ACCEL_DANCE},
    {"goten_trunks", TAG_OPT_TAG_DAMAGE_GOTEN_TRUNKS},
    {"gotenks_fusion", TAG_OPT_TAG_DAMAGE_GOTEN_TRUNKS},
    {"gotenks_fusion_trunks_lead", TAG_OPT_TAG_DAMAGE_GOTEN_TRUNKS},
    {"team_spirit_bomb", TAG_OPT_TAG_DAMAGE_TEAM_SPIRIT_BOMB},
    {"team_spirit_bomb_partner_lead", TAG_OPT_TAG_DAMAGE_TEAM_SPIRIT_BOMB},
    {"purple_comet", TAG_OPT_TAG_DAMAGE_PURPLE_COMET},
    {"ssj3_ssj2_assault", TAG_OPT_TAG_DAMAGE_RIVALS},
    {"ssj3_ssj2_assault_goku_lead", TAG_OPT_TAG_DAMAGE_RIVALS},
    {"bt4_blue_galick_kamehameha", TAG_OPT_TAG_DAMAGE_BLUE_GALICK},
    {"ssg_relay", TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY},
};

/* The option that holds this plan's own amount, -1 when it has none. */
s32 TagAttackDamage_Option(const char *plan) {
    u32 i;
    if (!plan) return -1;
    for (i = 0; i < sizeof(damageRows) / sizeof(damageRows[0]); i++)
        if (!strcmp(damageRows[i].plan, plan)) return damageRows[i].option;
    return -1;
}
/* Damage of one attack played with this plan: the attack's own amount, or the general amount (Tag Attacks > Tag
   Attack Damage) while its own is 0. The sacrifice multiplier is the caller's. */
s32 TagAttackDamage_Budget(const char *plan) {
    s32 option = TagAttackDamage_Option(plan), own = option >= 0 ? Port_TagOption(option) : 0;
    return own > 0 ? own : Port_TagOption(TAG_OPT_TAG_ATTACK_DAMAGE);
}
/* Joins the damage flags of every portion: 1 (BTL_DMG_NO_DEFENSE: the victim's damage-taken multipliers are
   skipped, every enemy takes the set amount) for "Same for everyone", 0 for "By enemy toughness". */
s32 TagAttackDamage_Flags(void) { return Port_TagOption(TAG_OPT_TAG_DAMAGE_SCALING) ? 0 : 1; }
