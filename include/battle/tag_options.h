#ifndef BATTLE_TAG_OPTIONS_H
#define BATTLE_TAG_OPTIONS_H
/* One catalogue for the native menu, F1 window, persistence and range checks.
   Keep existing IDs stable when adding options. */
#define TAG_OPTION_GROUPS(X) \
 X("Revival") X("Combat") X("Cinematics") X("Targeting and Views") X("HUD") X("Controllers") X("Training") X("Fusion") X("Outnumbered") X("Giants") X("Stages") X("HUD Text") X("Controls") X("Tag Attacks") X("Tag Attack Damage")
#define TAG_OPTION_LIST(X) \
 X(REVIVE,"tag_revive","Revive Teammates",0,0,1,1,1,"Stay near a fallen teammate. Movement and blocking are allowed.") \
 X(REVIVE_SECONDS,"tag_revive_seconds","Revival Time",0,1,15,1,3,"Seconds spent inside the revival ring.") \
 X(REVIVE_STOCKS,"tag_revive_stocks","Revival Cost",0,0,5,1,2,"Blast stocks paid by the rescuer.") \
 X(REVIVE_RADIUS,"tag_revive_radius","Revival Range",0,15,120,5,45,"Distance from the fallen teammate, in game units.") \
 X(TAKEOVER,"tag_takeover","Teammate Takeover",1,0,1,1,1,"After a KO, press Square to control a living CPU teammate.") \
 X(RING_OUT,"tag_ring_out","Ring Outs",1,0,1,1,1,"Leaving the tournament ring permanently eliminates that fighter.") \
 X(CPU_TRANSFORM,"tag_cpu_transform","CPU Transformations",1,0,200,10,100,"100 percent is normal. Zero disables CPU transformations.") \
 X(SHARED_CLASH,"tag_shared_clash","Beam Clash Camera",2,0,1,1,0,"Clash participants use the clash camera. Optionally share it with everyone.") \
 X(UNLOCKED_HUD,"tag_unlocked_hud","Unlocked Enemy HUD",3,0,2,1,2,"Always show, show with one enemy, or hide while locked off.") \
 X(FUSIONS,"tag_fusions","Allow Fusions",7,0,1,1,1,"Allow fusion moves.") \
 X(TRAIN_HEALTH,"tag_training_health","Recover Health",6,0,1,1,1,"Recover health after two seconds without damage in training.") \
 X(TRAIN_KI,"tag_training_ki","Full Ki",6,0,1,1,1,"Keep ki full in modded training.") \
 X(TRAIN_STOCKS,"tag_training_stocks","Full Blast Stocks",6,0,1,1,1,"Keep blast stocks full in modded training.") \
 X(ALLY_PANEL,"tag_ally_panel","Side Ally Health",4,0,1,1,0,"Show the teammate health list beside your view.") \
 X(ALLY_OVERHEAD,"tag_ally_overhead","Ally Overhead Health",4,0,1,1,1,"Show health above other living teammates.") \
 X(ENEMY_OVERHEAD,"tag_enemy_overhead","Enemy Overhead Health",4,0,1,1,1,"Show health above opponents.") \
 X(TARGET_MARKER,"tag_target_marker","Target Indicator",3,0,1,1,1,"Mark the fighter you are targeting.") \
 X(SHARED_ULTIMATE,"tag_shared_ultimate","Ultimate Camera",2,0,1,1,1,"Show the move's camera to everyone when it takes priority.") \
 X(SHARED_RUSH,"tag_shared_rush","Rush Attack Camera",2,0,1,1,0,"Participants follow the rush. Switch other players' views too.") \
 X(SHARED_GRAB,"tag_shared_grab","Grab Camera",2,0,1,1,0,"Participants follow the grab. Switch other players' views too.") \
 X(SHARED_MELEE,"tag_shared_melee","Melee Clash Camera",2,0,1,1,0,"Share the close combat clash camera with everyone.") \
 X(SHARED_VANISH,"tag_shared_vanish","Vanish Clash Camera",2,0,1,1,0,"Share the vanish battle camera with everyone.") \
 X(SHARED_TRANSFORM,"tag_shared_transform","Transformation Camera",2,0,1,1,1,"Show transformations to everyone, or keep player views.") \
 X(CAMERA_DISTANCE,"tag_camera_distance","Battle Camera Distance",3,70,180,10,100,"Normal combat camera distance. Authored cinematic shots stay intact.") \
 X(REVIVE_HEALTH,"tag_revive_health","Revival Health",0,5,100,5,25,"Percent of maximum health restored by a revival.") \
 X(REVIVE_RING,"tag_revive_ring","Show Revival Ring",0,0,1,1,1,"Show the range ring around fallen teammates.") \
 X(REVIVE_OPACITY,"tag_revive_opacity","Revival Ring Opacity",0,0,100,5,45,"How visible the revival range ring is, in percent.") \
 X(CONTROLLER_CHECK,"tag_controller_check","Controller Check In",5,0,1,1,1,"Require players to join with their own Start button before selecting.") \
 X(KEEP_CHECKINS,"tag_keep_checkins","Remember Controllers",5,0,1,1,1,"Keep player assignments until the game closes.") \
 X(ALL_SELECT,"tag_all_select","Shared Character Selection",5,0,1,1,0,"Let every controller use character selection. P1 can always go back.") \
 X(SLOT_LABELS,"tag_slot_labels","Player Slot Labels",5,0,1,1,1,"Show which player owns each character selection slot.") \
 X(EXTRA_INTROS,"tag_extra_intros","Fighter Intros",1,0,1,1,1,"Play an entrance for every fighter instead of only the team leaders.") \
 X(CINEMATIC_PAUSE,"tag_cinematic_pause","Special Move Pause",2,0,2,1,2,"Pause everyone else, only the target, or nobody during a move's startup. Camera sharing is separate.") \
 X(THREE_WIDE,"tag_three_wide","Three Player Layout",3,0,1,1,1,"Full width bottom view, or a centered bottom view the same size as the top two.") \
 X(TIMED_FUSIONS,"tag_timed_fusions","Timed Dance Fusions",7,0,1,1,1,"Fusion Dance partners separate when their timer expires. Potara is permanent.") \
 X(FUSION_SECONDS,"tag_fusion_seconds","Fusion Time Limit",7,10,300,10,80,"Fusion Dance time limit in seconds.") \
 X(FUSION_METER,"tag_fusion_meter","Fusion Time Meter",7,0,1,1,1,"Show time remaining for temporary Fusion Dance fusions.") \
 X(FUSION_SWAP,"tag_fusion_swap","Switch Fusion Control",7,0,1,1,1,"Two human fusion partners take turns controlling their fused fighter.") \
 X(FUSION_SWAP_SECONDS,"tag_fusion_swap_seconds","Control Switch Time",7,5,60,5,20,"Seconds of play before the other fusion partner takes control.") \
 X(FUSION_OWNER,"tag_fusion_owner","Show Fusion Controller",11,0,1,1,1,"Show which player is controlling the fused fighter.") \
 X(FUSION_COUNTDOWN,"tag_fusion_countdown","Control Switch Countdown",11,0,1,1,1,"Show who takes control next during the final five seconds before a switch.") \
 X(BEAM_ASSIST,"tag_beam_assist","Allow Beam Assists",1,0,1,1,1,"Press R3 near a struggling teammate to assist. Costs one blast stock.") \
 X(BEAM_ASSIST_POWER,"tag_beam_assist_power","Assist Power",1,110,300,10,150,"Push and damage multiplier with one helper, in percent. Stacks up to 300 percent.") \
 X(BEAM_ASSIST_CPU,"tag_beam_assist_cpu","CPU Beam Assists",1,0,1,1,1,"Nearby CPU teammates can join beam struggles.") \
 X(BEAM_ASSIST_RANGE,"tag_beam_assist_range","Assist Range",1,30,150,10,60,"Maximum distance from the struggling teammate.") \
 X(GIANTS,"tag_giants","Larger Giants",9,0,1,1,0,"Increase giant bodies and their collision volumes together.") \
 X(GIANT_SIZE,"tag_giant_size","Giant Size",9,100,400,25,200,"Percent of native size. Normal-sized fighters are unchanged.") \
 X(GIANT_SPEED,"tag_giant_speed","Giant Attack Speed",9,25,100,5,75,"Ordinary attacks only. Cinematic animations keep their normal timing.") \
 X(GIANT_DAMAGE,"tag_giant_damage","Giant Melee Damage",9,100,500,25,150,"Percent of ordinary melee damage while larger giants are enabled.") \
 X(GIANT_ARMOR,"tag_giant_armor","Giant Armor",9,0,5,1,1,"Extra stagger resistance. Damage and armor-breaking moves still work.") \
 X(GIANT_CAMERA,"tag_giant_camera","Giant Camera Distance",9,100,250,10,150,"Extra distance for normal follow cameras; cinematic cameras stay unchanged.") \
 X(SPECTATE_FALLEN,"tag_spectate_fallen","Watch Fallen Fighters",3,0,1,1,1,"Include defeated fighters when the target button switches the spectator camera.") \
 X(SPECTATOR_HINTS,"tag_spectator_hints","Spectator Hints",11,0,1,1,1,"Show camera switching and teammate takeover controls while spectating.") \
 X(TARGET_STYLE,"tag_target_style","Target Marker Look",3,0,3,1,0,"Choose an arrow, a ring, a corner reticle, or arrow and ring.") \
 X(TARGET_STICK,"tag_target_stick","Right Stick Targeting",12,0,2,1,2,"Off, hold the target button and flick, or flick alone. Locked off, the stick still moves the camera.") \
 X(ATTACK_WARNING,"tag_attack_warning","Enemy Attack Indicators",4,0,1,1,0,"Red pointers mark enemies targeting you and flash when they attack.") \
 X(STYLED_HUD,"tag_styled_hud","Styled Battle Indicators",4,0,1,1,1,"Use the mod's beveled health, revival and fusion meters and gold target arrow.") \
 X(OUTNUMBERED,"tag_outnumbered","Outnumbered Assistance",8,0,3,1,0,"Off, Balanced, Strong, or Custom. Help fighters on the smaller living team.") \
 X(OUT_SCOPE,"tag_out_scope","When to Help",8,0,1,1,1,"Smaller teams only, or also recovery help against two or more attackers.") \
 X(OUT_HUMANS,"tag_out_humans","Players Only",8,0,1,1,0,"Apply assistance only to human-controlled fighters.") \
 X(OUT_DAMAGE,"tag_out_damage","Custom Damage Bonus",8,0,100,5,15,"Bonus per team-size disadvantage. Total damage is capped at 300 percent.") \
 X(OUT_DEFENSE,"tag_out_defense","Custom Damage Reduction",8,0,60,5,10,"Reduction per team-size disadvantage. At least 40 percent damage remains.") \
 X(OUT_RECOVERY,"tag_out_recovery","Custom Recovery Speed",8,100,300,10,150,"Speed of ordinary hit reactions and recovery. Cinematics are unchanged.") \
 X(OUT_PROTECTION,"tag_out_protection","Custom Get Up Protection",8,0,30,1,5,"Tenths of a second protected from ordinary hits. Specials and grabs still work.") \
 X(OUT_BREAKER,"tag_out_breaker","Custom Combo Breaker",8,0,30,1,12,"Hits before an escape, with a five-second cooldown. Zero disables it.") \
 X(LOCAL_CINEMATICS,"tag_local_cinematics","Keep Moves Nearby",2,0,1,1,0,"Stage attacks and transformations near their starting point, with terrain and arena safety checks.") \
 X(PLAYER_LABELS,"tag_player_labels","Player Corner Labels",11,0,1,1,0,"Show P1, P2 and CPU labels in the corner of each view.") \
 X(SHARED_SPECIAL,"tag_shared_special","Special Attack Camera",2,0,1,1,0,"Switch everyone's camera for ordinary beam and projectile specials.") \
 X(MAP_SIZE,"tag_map_size","Map Size",10,100,300,25,100,"Scale the arena, terrain and water together. Applies on the next stage load; fighters keep their normal size.") \
 X(REVIVE_WAVE_HEIGHT,"tag_revive_wave_height","Ring Wave Height",0,0,80,1,8,"Height of the traveling edge around the revival ring. Zero makes it flat.") \
 X(REVIVE_WAVE_SPEED,"tag_revive_wave_speed","Ring Wave Speed",0,0,500,25,100,"Speed of the traveling edge. 100 percent is one cycle per second; zero holds it still.") \
 X(NATIVE_HUD,"tag_native_hud","Base Game HUD",4,0,1,1,1,"Show the original health, ki, timer and battle prompts. Mod indicators have their own switches.") \
 X(COMBO_METER,"tag_combo_meter","Combo Hit Counter",4,0,1,1,1,"Show the number of hits in a combo.") \
 X(DAMAGE_METER,"tag_damage_meter","Damage Counter",4,0,1,1,1,"Show the damage dealt by a combo or special move.") \
 X(CLASH_QTE,"tag_clash_qte","Clash Button Prompts",1,0,1,1,0,"Replace clash mashing and stick spinning with successive button prompts. A wrong press briefly locks your input.") \
 X(HIDE_ALL_HUD,"tag_hide_all_hud","Hide All HUD",4,0,1,1,0,"Hide original and modded battle displays. Menus remain available; individual HUD choices are remembered.") \
 X(FUSION_TIME_TEXT,"tag_fusion_time_text","Fusion Time Text",11,0,1,1,1,"Show seconds left in a temporary fusion, separately from its meter.") \
 X(SPECTATOR_NAME,"tag_spectator_name","Spectated Fighter Name",11,0,1,1,1,"Show who you are watching, separately from the spectator controls.") \
 X(ALLY_NAMES,"tag_ally_names","Side Ally Names",11,0,1,1,1,"Show teammate names and status in the side panel. Health meters remain visible.") \
 X(REVIVE_PROGRESS_TEXT,"tag_revive_progress_text","Revival Progress Text",11,0,1,1,1,"Show the revival percentage. Turning this off keeps the progress meter.") \
 X(REVIVE_COST_TEXT,"tag_revive_cost_text","Revival Cost Text",11,0,1,1,1,"Show how many blast stocks you still need to revive a teammate.") \
 X(FUSION_REQUEST_TEXT,"tag_fusion_request_text","Fusion Request Text",11,0,1,1,1,"Show incoming fusion requests and the accept button.") \
 X(ASSIST_POWER_TEXT,"tag_assist_power_text","Beam Assist Power Text",11,0,1,1,1,"Show the power bonus during a beam assist.") \
 X(ASSIST_HINT_TEXT,"tag_assist_hint_text","Beam Assist Hint",11,0,1,1,1,"Show the button hint when a teammate can be assisted.") \
 X(PRACTICE_LABELS,"tag_practice_labels","Practice Fighter Labels",11,0,1,1,1,"Show player and dummy difficulty labels above practice fighters.") \
 X(PRACTICE_ROSTER,"tag_practice_roster","Practice Player List",11,0,1,1,1,"Show connected players and ping while in the practice map.") \
 X(PRACTICE_PROMPTS,"tag_practice_prompts","Practice Challenge Hints",11,0,1,1,1,"Show challenge requests, menu hints and character-change messages in practice.") \
 X(PRACTICE_RECOVERY_TEXT,"tag_practice_recovery_text","Practice Recovery Countdown",11,0,1,1,1,"Show the countdown before getting up again in practice.") \
 X(WAVE_TITLE_TEXT,"tag_wave_title_text","Gauntlet Wave Titles",11,0,1,1,1,"Show the title when a new gauntlet wave begins.") \
 X(ROUND_END_TEXT,"tag_round_end_text","Gauntlet Round End Text",11,0,1,1,1,"Show the round-over message between gauntlet waves.") \
 X(CORPSE_SAFETY,"tag_corpse_safety","Keep Fallen Fighters in Bounds",0,0,1,1,1,"Catch KO'd fighters at the lower stage boundary so teammates can reach them. Ring-outs remain permanent.") \
 X(TARGET_BUTTON,"tag_target_button","Target Button",12,0,15,1,1,"Change target and cycle spectator views. Uses your keyboard or controller binding for this button.") \
 X(TARGET_HOLD,"tag_target_hold","Target Button Hold Time",12,0,1000,25,0,"How long to hold before switching targets. Zero is a tap. With a shared lock-off button, release to switch.") \
 X(LOCKOFF,"tag_lockoff","Allow Lock Off",12,0,1,1,1,"Allow free flight without a target. Locking on again selects the enemy nearest the centre of your camera.") \
 X(LOCKOFF_BUTTON,"tag_lockoff_button","Lock Off Button",12,0,15,1,1,"Use the target button with a longer hold, or choose a separate button.") \
 X(LOCKOFF_HOLD,"tag_lockoff_hold","Lock Off Hold Time",12,0,1000,25,50,"How long to hold before unlocking. A shared button always gives you time to release for a target switch.") \
 X(TARGET_ORDER,"tag_target_order","Target Switch Order",12,0,2,1,0,"Cycle targets from left to right on screen, nearest first, or in character selection order.") \
 X(TARGET_ATTACKER,"tag_target_attacker","Target Incoming Attacker",12,0,2,1,1,"Never, on a target-button press during an attack warning, or automatically after taking damage.") \
 X(TARGET_AFTER_KO,"tag_target_after_ko","Target After a KO",12,0,1,1,0,"Choose the enemy nearest the centre of your camera, or use the normal next-target order.") \
 X(MENU_BUTTON,"tag_menu_button","Mod Menu Button",12,0,8,1,0,"Button that opens or closes the modded mode list from the main menu.") \
 X(MENU_HINT,"tag_menu_hint","Show Mod Menu Hint",12,0,1,1,1,"Show the mod menu button on the main menu.") \
 X(MELEE_CONTACT,"tag_melee_contact","Hit Other Enemies",1,0,1,1,1,"Melee hits can strike every enemy touching the attack, even when you are locked onto someone else. Grabs remain one-on-one.") \
 X(CPU_LEVEL_ALLIES,"tag_cpu_level_allies","CPU Level: Your Team",1,0,5,1,0,"For CPUs on a team with a player (CPU only: Team 1) that have no level of their own. Game default uses the setup page's COM Level.") \
 X(CPU_LEVEL_ENEMIES,"tag_cpu_level_enemies","CPU Level: Opposing Teams",1,0,5,1,0,"For opposing CPUs that have no level of their own. Game default uses the setup page's COM Level.") \
 X(CPU_REVIVE,"tag_cpu_revive","CPU Revives On Its Own",0,0,2,1,1,"Off, sometimes or often: CPU fighters decide by themselves to go and revive a fallen teammate (their level, health, stocks, distance, enemies and how long it has been down count). Same cost, time and range as players.") \
 X(FRIENDLY_FIRE,"tag_friendly_fire","Friendly Fire",1,0,1,1,0,"Teammates can hurt each other with hits and blasts. Grabs and clashes stay between enemies.") \
 X(HEALTH_P1,"tag_health_p1","Health: Player 1",1,50,300,25,100,"Starting health of player 1's fighter. Also L1 / R1 on the player's card in team setup.") \
 X(HEALTH_P2,"tag_health_p2","Health: Player 2",1,50,300,25,100,"Starting health of player 2's fighter. Also L1 / R1 on the player's card in team setup.") \
 X(HEALTH_P3,"tag_health_p3","Health: Player 3",1,50,300,25,100,"Starting health of player 3's fighter. Also L1 / R1 on the player's card in team setup.") \
 X(HEALTH_P4,"tag_health_p4","Health: Player 4",1,50,300,25,100,"Starting health of player 4's fighter. Also L1 / R1 on the player's card in team setup.") \
 X(HEALTH_CPU_ALLIES,"tag_health_cpu_allies","Health: CPUs on Your Team",1,50,300,25,100,"Starting health of CPU teammates in Team Battle, Free For All and Training.") \
 X(HEALTH_CPU_ENEMIES,"tag_health_cpu_enemies","Health: Opposing CPUs",1,50,300,25,100,"Starting health of opposing CPUs in Team Battle, Free For All and Training.") \
 X(MESSAGE_POSITION,"tag_message_position","Mod Messages",4,0,1,1,0,"Where revival, fusion request, beam assist and spectator messages appear: their usual places, or in a column under your health bar.") \
 X(SPECIAL_DARKEN,"tag_special_darkening","Darken the Scene During Specials",2,0,1,1,1,"The scene darkens while a special attack starts. Applies to everyone in the match.") \
 X(KEEP_TARGET,"tag_keep_target","Keep My Target Until Defeated",12,0,1,1,0,"No automatic target change while your target stands. Manual switching still works.") \
 X(TAUNT_BUTTON,"tag_taunt_button","Taunt Button",12,0,3,1,0,"Plays your fighter's own taunt while standing or moving. No gameplay effect.") \
 X(UPDATE_CHECK,"tag_update_check","Check for Updates",12,0,1,1,1,"When the game starts, ask the mod's public GitHub releases page once (3 seconds at most) and say so if a newer version exists. Nothing about you is sent.") \
 X(RUMBLE_ENTRY_SECONDS,"tag_rumble_entry_seconds","Royal Rumble Entry Timer",1,10,90,5,30,"Seconds between Royal Rumble entrants.") \
 X(RUMBLE_MIN_FIELD,"tag_rumble_min_field","Royal Rumble Minimum Field",1,2,6,1,2,"A new entrant arrives at once when fewer fighters than this are standing.") \
 X(REVIVE_ASK_BUTTON,"tag_revive_ask_button","Ask to Be Revived Button",12,0,15,1,13,"While you are down and watch a CPU teammate that can revive you, this button asks it to come.") \
 X(REVIVE_SEND_BUTTON,"tag_revive_send_button","Send a Teammate Button",12,0,15,1,0,"While you target a fallen teammate, this button sends the nearest CPU teammate that can revive it.") \
 X(RUMBLE_ELIMINATION,"tag_rumble_elimination","Royal Rumble Elimination",1,0,2,1,0,"KO, KO or ring-out, or ring-outs only (Tournament of Power: a KO only stuns).") \
 X(TAG_ATTACKS,"tag_attacks","Tag Team Attacks",13,0,1,1,1,"With a full tag meter press Charge Ki, Triangle and Left. A teammate with a full meter who targets the same enemy answers with the same input within five seconds.") \
 X(TAG_ATTACK_DAMAGE,"tag_attack_damage","Tag Attack Damage",13,0,100000,1000,15000,"Damage of one tag attack. One health bar is 10000.") \
 X(TAG_ATTACK_SECONDS,"tag_attack_seconds","Tag Meter Charge Time",13,1,600,1,25,"Seconds a fighter needs to fill its tag meter.") \
 X(TAG_ATTACK_KEEP,"tag_attack_keep_meter","Keep Meter on a Miss",13,0,1,1,0,"The starter keeps its tag meter when its rush dash misses.") \
 X(TAG_ATTACK_TRAINING,"tag_attack_training_full","Full Tag Meters in Training",13,0,1,1,1,"Tag meters stay full in modded training.") \
 X(TAG_ATTACK_METER,"tag_attack_meter","Tag Attack Meter",4,0,1,1,1,"Show each fighter's tag meter under its health.") \
 X(SHARED_TAG_ATTACK,"tag_shared_tag_attack","Tag Attack Camera",2,0,1,1,0,"Participants watch the tag attack. Optionally show it to everyone and pause the other fighters.") \
 X(TAG_ATTACK_SACRIFICE,"tag_attack_sacrifice","Goku and Piccolo Sacrifice",13,0,1,1,1,"The Special Beam Cannon pair attack also hurts Goku and deals more damage.") \
 X(TAG_ATTACK_SACRIFICE_POWER,"tag_attack_sacrifice_power","Sacrifice Damage",13,100,500,25,200,"Damage of the sacrifice attack to the enemy and to Goku, in percent.") \
 X(TAG_ATTACK_SPIRIT_BOMB,"tag_attack_spirit_bomb","Team Spirit Bomb",13,0,1,1,0,"Goku (End) and any teammate use the Team Spirit Bomb instead of their usual tag attack.") \
 X(TAG_ATTACK_COST,"tag_attack_cost","Tag Attack Cost",13,0,3,1,0,"What each of the two fighters pays besides its tag meter, taken when the dash connects. A call needs the caller and a teammate who can both pay.") \
 X(TAG_ATTACK_SECOND,"tag_attack_second_input","Second Tag Attack (Right)",13,0,1,1,1,"Charge Ki, Triangle and Right call the pair's second attack. Right is only taken with a full meter and a teammate who can join; otherwise it stays the normal super.") \
 X(TAG_DAMAGE_SCALING,"tag_attack_damage_scaling","Damage on Tough and Weak Enemies",14,0,1,1,0,"By enemy toughness: tough fighters take less, weak ones more.") \
 X(TAG_DAMAGE_DOUBLE_FINISH,"tag_attack_damage_double_finish","Double Finish",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_LAUNCH_AND_BLAST,"tag_attack_damage_launch_and_blast","Launch and Blast",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_DOUBLE_TROUBLE,"tag_attack_damage_double_trouble","Double Trouble",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_SPECIAL_BEAM_CANNON,"tag_attack_damage_special_beam_cannon","Special Beam Cannon",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_FATHER_SON_KAMEHAMEHA,"tag_attack_damage_father_son_kamehameha","Father-Son Kamehameha",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_GOHAN_KRILLIN,"tag_attack_damage_gohan_krillin","Gohan + Krillin",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_FINAL_SHINE,"tag_attack_damage_final_shine","10x Kamehameha + Final Shine",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_FINAL_KAMEHAMEHA,"tag_attack_damage_final_kamehameha","Final Kamehameha",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_FATHER_SON_GALICK,"tag_attack_damage_father_son_galick","Father-Son Galick Gun",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_ACCEL_DANCE,"tag_attack_damage_accel_dance","Accel Dance",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_GOTEN_TRUNKS,"tag_attack_damage_goten_trunks","Goten + Kid Trunks",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_TEAM_SPIRIT_BOMB,"tag_attack_damage_team_spirit_bomb","Team Spirit Bomb",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_PURPLE_COMET,"tag_attack_damage_purple_comet","Purple Comet",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_RIVALS,"tag_attack_damage_rivals","Cooperation Between Rivals",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_BLUE_GALICK,"tag_attack_damage_blue_galick","Blue Galick-Kamehameha",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_DAMAGE_CRIMSON_RELAY,"tag_attack_damage_crimson_relay","Crimson Relay",14,0,100000,500,0,TAG_DAMAGE_HELP) \
 X(TAG_ATTACK_CPU,"tag_attack_cpu","CPU Tag Attacks",13,0,2,1,0,"On: CPU fighters call and answer tag attacks. Answer players only: they never call one but still answer a player's call. Off: they never call or answer one; players still can.") \
 X(TAG_CHASE,"tag_chase","Team Chase",13,0,1,1,1,"After a blow sends an enemy flying, teammates take turns chasing it with Cross and finish together with Triangle.") \
 X(TAG_CHASE_LINKS,"tag_chase_links","Team Chase: Chases Before the Finisher",13,1,8,1,3,"How many chases come before the team finisher.") \
 X(TAG_CHASE_METER,"tag_chase_meter","Team Chase: Tag Meter",13,0,2,1,2,"What a chase does to tag meters: each landed chase adds 8 % to the chaser's, no change, or the opener pays 25 %.") \
 X(TAG_CHASE_LARGE_HUD,"tag_chase_large_hud","Team Chase: Larger Center Prompt",13,0,1,1,0,"The chase prompt is drawn larger in the middle of your view.") \
 X(ACTIVE_RAGDOLLS,"tag_active_ragdolls","Active Ragdolls",1,0,1,1,0,"Offline only. Fighters tumble after launches and struggle to stay up when exhausted or at 30% health or less.")
/* Group 14, one row per tag attack (TAG_DAMAGE_DOUBLE_FINISH .. TAG_DAMAGE_CRIMSON_RELAY): the attack's own damage,
   0 = the general amount (TAG_ATTACK_DAMAGE). Help kept short: the native menu draws it on one line. */
#define TAG_DAMAGE_HELP "This attack's own damage. One health bar is 10000."
#define TAG_OPTION_ENUM(id,key,label,group,min,max,step,def,help) TAG_OPT_##id,
enum {
    TAG_OPTION_LIST(TAG_OPTION_ENUM)
    TAG_OPT_COUNT
};
#undef TAG_OPTION_ENUM
typedef struct TagOptionInfo {
    const char *key, *label, *help;
    int group, min, max, step, initial;
} TagOptionInfo;
#define TAG_OPTION_INFO(id,key,label,group,min,max,step,def,help) {key,label,help,group,min,max,step,def},
static const TagOptionInfo tagOptionInfo[TAG_OPT_COUNT]={TAG_OPTION_LIST(TAG_OPTION_INFO)};
#undef TAG_OPTION_INFO
#define TAG_GROUP_NAME(name) name,
static const char *tagOptionGroups[]={TAG_OPTION_GROUPS(TAG_GROUP_NAME)};
#undef TAG_GROUP_NAME
#define TAG_OPTION_GROUP_COUNT 15
/* An option the running disc has no use for is left out of the settings lists (its saved value is kept):
   the Blue Galick-Kamehameha and Crimson Relay are BT4 attacks. */
static inline int TagOption_Shown(int id, int bt4) {
    return (id != TAG_OPT_TAG_DAMAGE_BLUE_GALICK && id != TAG_OPT_TAG_DAMAGE_CRIMSON_RELAY) || bt4;
}
/* The settings lists show the options in catalogue order, except CPU Tag Attacks: appended (ids are stable: saved
   files and online rooms use them), it is listed right after the Tag Team Attacks switch. The team chase's four rows,
   appended after it, close the Tag Attacks page in catalogue order. k-th listed option. */
static inline int TagOption_ListId(int k) {
    int i;
    for (i = 0; i < TAG_OPT_COUNT; i++) {
        if (i == TAG_OPT_TAG_ATTACK_CPU) continue;
        if (k-- == 0) return i;
        if (i == TAG_OPT_TAG_ATTACKS && k-- == 0) return TAG_OPT_TAG_ATTACK_CPU;
    }
    return -1;
}
/* CPU Tag Attacks (tag_attack_cpu), every team alike: 0 On (CPU fighters call and answer), 1 Answer players only
   (no CPU calls; a CPU teammate still answers a call), 2 Off (CPUs neither call nor answer; players still team up). */
static inline int TagOption_CpuCalls(int mode) { return mode == 0; }
static inline int TagOption_CpuAnswers(int mode) { return mode != 2; }
/* These switches only draw information. In a room they stay local; gameplay
   and cinematic rules still come from the host. Keep this explicit so adding
   a gameplay setting to the HUD category cannot accidentally desynchronize it. */
static inline int TagOption_IsPresentation(int id) {
    switch(id) {
    case TAG_OPT_ALLY_PANEL: case TAG_OPT_ALLY_OVERHEAD: case TAG_OPT_ENEMY_OVERHEAD:
    case TAG_OPT_TARGET_MARKER: case TAG_OPT_TARGET_STYLE: case TAG_OPT_UNLOCKED_HUD:
    case TAG_OPT_REVIVE_RING: case TAG_OPT_REVIVE_OPACITY:
    case TAG_OPT_REVIVE_WAVE_HEIGHT: case TAG_OPT_REVIVE_WAVE_SPEED:
    case TAG_OPT_FUSION_METER: case TAG_OPT_FUSION_OWNER: case TAG_OPT_FUSION_COUNTDOWN:
    case TAG_OPT_SPECTATOR_HINTS: case TAG_OPT_ATTACK_WARNING: case TAG_OPT_STYLED_HUD:
    case TAG_OPT_PLAYER_LABELS: case TAG_OPT_NATIVE_HUD:
    case TAG_OPT_COMBO_METER: case TAG_OPT_DAMAGE_METER:
    case TAG_OPT_HIDE_ALL_HUD:
    case TAG_OPT_FUSION_TIME_TEXT:
    case TAG_OPT_TAG_ATTACK_METER:
    case TAG_OPT_SPECTATOR_NAME:
    case TAG_OPT_ALLY_NAMES:
    case TAG_OPT_REVIVE_PROGRESS_TEXT:
    case TAG_OPT_REVIVE_COST_TEXT:
    case TAG_OPT_FUSION_REQUEST_TEXT:
    case TAG_OPT_ASSIST_POWER_TEXT:
    case TAG_OPT_ASSIST_HINT_TEXT:
    case TAG_OPT_PRACTICE_LABELS:
    case TAG_OPT_PRACTICE_ROSTER:
    case TAG_OPT_PRACTICE_PROMPTS:
    case TAG_OPT_PRACTICE_RECOVERY_TEXT:
    case TAG_OPT_WAVE_TITLE_TEXT:
    case TAG_OPT_ROUND_END_TEXT: case TAG_OPT_MENU_HINT: case TAG_OPT_MENU_BUTTON:
    case TAG_OPT_MESSAGE_POSITION: case TAG_OPT_UPDATE_CHECK:
    case TAG_OPT_TAG_CHASE_LARGE_HUD:
        return 1;
    default:return 0;
    }
}
#ifdef __cplusplus
extern "C" {
#endif
int Port_TagOption(int option);
void Port_TagOptionSet(int option,int value);
#ifdef __cplusplus
}
#endif
#endif
