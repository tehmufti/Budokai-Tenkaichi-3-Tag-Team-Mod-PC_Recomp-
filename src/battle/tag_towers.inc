/* Tower presets of the Fighter Gauntlet (hand-written, not generated): one floor after another with a rising CPU
   level (0 = the lowest setting) and a boss with twice the health on the top floor (TAG_TOWER_BOSS_HEALTH).
   Included after tag_gauntlets.inc by src/battle/tag_challenge.c and port/src/gs/menu_text.c. */
#define TAG_TOWER_BOSS_HEALTH 200
static const TagWave tower_bt3_0[] = {
{"Cui",0,1,{{85,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Dodoria & Zarbon",0,2,{{84,0,{-1,-1,-1,-1,-1,-1,-1,-1}},{82,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Androids 19 & 20",1,2,{{103,0,{-1,-1,-1,-1,-1,-1,-1,-1}},{104,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Android 16",1,1,{{100,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Super Vegeta",2,1,{{33,0,{2,4,6,9,-1,-1,-1,-1}}}},
{"Perfect Cell",2,1,{{107,0,{2,4,6,9,-1,-1,-1,-1}}}},
{"Super 13",3,1,{{130,0,{2,4,6,322,-1,-1,-1,-1}}}},
{"BOSS: Super Perfect Cell",4,1,{{108,0,{2,4,6,322,-1,-1,-1,-1}}}},
};
static const TagWave tower_bt4_0[] = {
{"Cui",0,1,{{79,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Dodoria & Zarbon",0,2,{{84,0,{-1,-1,-1,-1,-1,-1,-1,-1}},{82,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Androids 19 & 20",1,2,{{103,0,{-1,-1,-1,-1,-1,-1,-1,-1}},{185,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Android 16",1,1,{{100,0,{-1,-1,-1,-1,-1,-1,-1,-1}}}},
{"Super Vegeta",2,1,{{33,0,{2,4,6,9,-1,-1,-1,-1}}}},
{"Perfect Cell",2,1,{{107,0,{2,4,6,9,-1,-1,-1,-1}}}},
{"Super 13",3,1,{{130,0,{2,4,6,322,-1,-1,-1,-1}}}},
{"BOSS: Super Perfect Cell",4,1,{{224,0,{1,4,322,-1,-1,-1,-1,-1}}}},
};
static const TagGauntlet towers[] = {
{"Tower",0,8,2,tower_bt3_0},
{"Tower",1,8,2,tower_bt4_0},
};
