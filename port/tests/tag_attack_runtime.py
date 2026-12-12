#!/usr/bin/env python3
"""Tag team attacks in the real game: each case stages a three-fighter match (two teammates and one enemy, the
casts of the plans), lets the fixture in src/battle/tag_attack_test.c make the offer, and checks that the dash
connects, the plan plays to its end, its damage goes through the native damage path and the fighters are handed
back to their native actions.

    python port/tests/tag_attack_runtime.py --exe port/build/bt3.exe --data gamedata [--case two_ki ...]
    python port/tests/tag_attack_runtime.py --exe ... --data gamedata-bt4 --bt4
    --renderer gpu --shots: pictures every third scene frame (BT3_TAG_SHOTS), turned into PNG frames
Results go to port/build/tag-attack-runtime/<case>/ (runtime.log, frames/)."""
import argparse
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
# name: (cast as "fighter:character" (0 = starter, 2 = its teammate, 1 = the enemy), expected plan, fixture case)
BT3 = {
    'two_ki': ('0:3,2:23,1:94', 'two_ki', 1),
    'two_melee': ('0:55,2:56,1:158', 'two_melee', 1),
    'mixed_ki_lead': ('0:112,2:55,1:117', 'mixed_ki_lead', 1),
    'mixed_ki_partner': ('0:55,2:112,1:117', 'mixed_ki_partner', 1),
    'early_goku_piccolo': ('0:0,2:22,1:77', 'early_goku_piccolo', 1),
    'holder_no_damage': ('0:0,2:22,1:77', 'early_goku_piccolo', 1, {'settings': ('tag_attack_sacrifice=0',)}),
    'holder_no_damage_reverse': ('0:22,2:0,1:77', 'early_goku_piccolo_piccolo_lead', 1, {'settings': ('tag_attack_sacrifice=0',)}),
    'early_goku_piccolo_piccolo_lead': ('0:22,2:0,1:77', 'early_goku_piccolo_piccolo_lead', 1),
    'shared_camera': ('0:3,2:23,1:94', 'two_ki', 1),
    'offer_timeout': ('0:3,2:23,1:94', None, 2),
    'dash_miss': ('0:3,2:23,1:94', None, 3),
    # a rush that runs out without the enemy (put far away as the dash begins): a missed tag attack as PCSX2 counts it
    # (the starter's meter spent, the partner's kept, no line); with Keep Meter on a Miss nobody pays
    'dash_whiff': ('0:3,2:23,1:94', None, 12),
    'dash_whiff_keep': ('0:3,2:23,1:94', None, 13),
    'father_son_kamehameha': ('0:16,2:4,1:108', 'father_son_kamehameha', 1),
    'father_son_kamehameha_goku_lead': ('0:4,2:16,1:108', 'father_son_kamehameha_goku_lead', 1),
    'gohan_krillin': ('0:13,2:25,1:92', 'gohan_krillin', 1),
    'gohan_krillin_krillin_lead': ('0:25,2:13,1:92', 'gohan_krillin_krillin_lead', 1),
    'ssj4_final': ('0:10,2:38,1:147', 'ssj4_final', 1),
    'ssj4_final_vegeta_lead': ('0:38,2:10,1:147', 'ssj4_final', 1),
    # the plan strikes' hit effect is sized by the striker, not the victim: the same scene on a small enemy
    'ssj4_final_kid_buu': ('0:10,2:38,1:117', 'ssj4_final', 1),
    'final_kamehameha': ('0:5,2:37,1:117', 'final_kamehameha', 1),
    'father_son_galick': ('0:40,2:33,1:107', 'father_son_galick', 1),
    'accel_dance': ('0:101,2:102,1:3', 'accel_dance', 1),
    'accel_dance_18_lead': ('0:102,2:101,1:3', 'accel_dance_18_lead', 1),
    'goten_trunks': ('0:46,2:44,1:114', 'goten_trunks', 1),
    'gotenks_fusion': ('0:47,2:45,1:114', 'gotenks_fusion', 1),
    'gotenks_fusion_trunks_lead': ('0:45,2:47,1:114', 'gotenks_fusion_trunks_lead', 1),
    'gotenks_fusion_small': ('0:47,2:45,1:117', 'gotenks_fusion', 1),
    'gotenks_fusion_large': ('0:47,2:45,1:92', 'gotenks_fusion', 1),
    'purple_comet': ('0:88,2:89,1:1', 'purple_comet', 1),
    'team_spirit_bomb': ('0:3,2:34,1:117', 'team_spirit_bomb', 1),
    'team_spirit_bomb_partner_lead': ('0:34,2:3,1:117', 'team_spirit_bomb_partner_lead', 1),
    # Goku (Mid) has no Team Spirit Bomb (only Goku (End) does): with the switch on he gets the general scene
    'team_spirit_bomb_mid': ('0:1,2:34,1:117', 'two_ki', 1),
    'spirit_bomb_off': ('0:3,2:34,1:117', 'final_kamehameha', 1),
    # Vegeta's ball is his own Big Bang Attack (0x14E lent into slot 5: trace 260; thrown at 222; its explosion at 237)
    'ssj3_ssj2_assault': ('0:36,2:6,1:117', 'ssj3_ssj2_assault', 1, {'needs': ('a=260 b=334 c=2 ', 'a=264 b=1024 c=222 ', 'a=263 b=2 c=237 ')}),
    'ssj3_ssj2_assault_goku_lead': ('0:6,2:36,1:117', 'ssj3_ssj2_assault_goku_lead', 1, {'needs': ('a=260 b=334 c=2 ', 'a=264 b=1024 c=222 ', 'a=263 b=2 c=237 ')}),
    # untested paths of phase 1
    'human_chord': ('0:3,2:23,1:94', 'two_ki', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1'}),
    'human_chord_views': ('0:3,2:23,1:94', 'two_ki', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '3'}),
    'cpu_start': ('0:3,2:23,1:94', None, 5),
    # CPU Tag Attacks (tag_attack_cpu) Answer players only / Off: the same CPU-only match sees no call in 3 minutes
    # ('force' 2 keeps these two long cases out of the default list; it forces no plan)
    'cpu_answer_only': ('0:3,2:23,1:94', None, 5, {'settings': ('tag_attack_cpu=1',), 'force': 2}),
    'cpu_off': ('0:3,2:23,1:94', None, 5, {'settings': ('tag_attack_cpu=2',), 'force': 2}),
    # Answer players only: a call made to a CPU teammate (the fixture's offer) is still answered and the plan plays
    'cpu_answer_offer': ('0:3,2:23,1:94', 'two_ki', 1, {'settings': ('tag_attack_cpu=1',), 'force': 2}),
    # the tag attack options (cost, second input on Right): opts = cost,second,direction,starter's stocks
    'second_right': ('0:3,2:33,1:94', 'team_spirit_bomb', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '0,1,2,-1'}),
    'second_left': ('0:3,2:33,1:94', 'final_kamehameha', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '0,1,1,-1'}),
    'second_ssj3_right': ('0:36,2:6,1:117', 'ssj3_ssj2_assault', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '0,1,2,-1'}),
    'second_ssj3_left': ('0:36,2:6,1:117', 'final_kamehameha', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '0,1,1,-1'}),
    'cost_stocks': ('0:3,2:23,1:94', 'two_ki', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '3', 'opts': '1,0,1,0'}),
    'cost_two_stocks': ('0:3,2:23,1:94', 'two_ki', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '2,0,1,1'}),
    'second_right_views': ('0:3,2:33,1:94', 'team_spirit_bomb', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '3', 'opts': '0,1,2,-1'}),
    # the damage settings ('lost': the health the victim must lose, 'less': 1 = less than that). By default every
    # enemy takes the general amount, 15000; an attack's own amount beats the general one, for both dash orders;
    # with By enemy toughness (tag_attack_damage_scaling=1) the game's own toughness scales it (Recoome, 87: less)
    'damage_default': ('0:3,2:23,1:94', 'two_ki', 1, {'lost': 15000}),
    'damage_own_amount': ('0:3,2:23,1:94', 'two_ki', 1, {'lost': 20000,
                          'settings': ('tag_attack_damage=12000', 'tag_attack_damage_double_finish=20000')}),
    'damage_general_amount': ('0:55,2:56,1:158', 'two_melee', 1, {'lost': 12000,
                              'settings': ('tag_attack_damage=12000', 'tag_attack_damage_double_finish=20000')}),
    'damage_order_lead': ('0:16,2:4,1:108', 'father_son_kamehameha', 1, {'lost': 12500,
                          'settings': ('tag_attack_damage_father_son_kamehameha=12500',)}),
    'damage_order_partner': ('0:4,2:16,1:108', 'father_son_kamehameha_goku_lead', 1, {'lost': 12500,
                             'settings': ('tag_attack_damage_father_son_kamehameha=12500',)}),
    'damage_same_tough': ('0:3,2:23,1:87', 'two_ki', 1, {'lost': 15000}),
    'damage_toughness_tough': ('0:3,2:23,1:87', 'two_ki', 1, {'lost': 15000, 'less': 1,
                               'settings': ('tag_attack_damage_scaling=1',)}),
    # a settings file of an older build still holds the removed follow-up switch: ignored without a word
    'old_follow_setting': ('0:3,2:23,1:94', 'two_ki', 1, {'lost': 15000, 'settings': ('tag_attack_follow_up=1',),
                           'silent': ('tag_attack_follow_up',)}),
    # with the rules and HUD options of the other native work (integration checks)
    'ff_two_ki': ('0:3,2:23,1:94', 'two_ki', 1, {'settings': ('tag_friendly_fire=1',)}),
    'handicap_two_ki': ('0:3,2:23,1:94', 'two_ki', 1, {'settings': ('tag_health_cpu_enemies=200', 'tag_health_p1=50'), 'keephp': 0}),
    'three_teams': ('0:3,2:23,1:94,3:117', 'two_ki', 1, {'BT3_TAG_ROSTER': '2,1,1'}),
    'hud_together': ('0:3,2:33,1:94,3:117', None, 4, {'BT3_TAG_ROSTER': '3,1', 'down': 2, 'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '3', 'opts': '1,0,1,0',
                     'settings': ('tag_message_position=1',)}),
    # every tag line together with the messages under the health bar: one view
    'hud_together_full': ('0:3,2:33,1:94,3:117', None, 4, {'BT3_TAG_ROSTER': '3,1', 'down': 2, 'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '1,0,1,0',
                          'settings': ('tag_message_position=1',)}),
    # references: a normal Blast 2 (fixture case 11), Piccolo's Special Beam Cannon then Goku's Kamehameha
    'ref_blast': ('0:23,2:3,1:94', None, 11, {'keephp': 1}),
    # normal-match references of the tag scenes' techniques ('slot': the Blast 2 / ultimate slot both fire)
    'ref_sbc': ('0:22,2:0,1:77', None, 11, {'keephp': 1, 'slot': 4}),
    'ref_father_son': ('0:16,2:4,1:108', None, 11, {'keephp': 1}),
    'ref_androids': ('0:101,2:102,1:3', None, 11, {'keephp': 1}),
    'ref_ssj4': ('0:10,2:38,1:147', None, 11, {'keephp': 1}),
    'ref_galick': ('0:40,2:33,1:107', None, 11, {'keephp': 1}),
    # the ultimate alone, 20 s: Goku (End)'s Super Spirit Bomb, Goku (Mid)'s Spirit Bomb (the Team Spirit Bomb's ball)
    'ref_spirit_bomb': ('0:3,2:34,1:117', None, 11, {'keephp': 1, 'slot': 4, 'BT3_TAG_REF_SOLO': '1'}),
    'ref_spirit_bomb_mid': ('0:1,2:34,1:117', None, 11, {'keephp': 1, 'slot': 4, 'BT3_TAG_REF_SOLO': '1'}),
    # Vegeta (Super Saiyan 2)'s own techniques alone (Cooperation Between Rivals' ball)
    'ref_vegeta_ssj2_s2': ('0:36,2:6,1:117', None, 11, {'keephp': 1, 'slot': 2, 'BT3_TAG_REF_SOLO': '1'}),
    'ref_vegeta_ssj2_s3': ('0:36,2:6,1:117', None, 11, {'keephp': 1, 'slot': 3, 'BT3_TAG_REF_SOLO': '1'}),
    'ref_vegeta_ssj2_s4': ('0:36,2:6,1:117', None, 11, {'keephp': 1, 'slot': 4, 'BT3_TAG_REF_SOLO': '1'}),
    # Royal Rumble as two teams (rules fixture 30: the rumble set-up only): CPU fighters start an attack themselves
    'rumble_teams': ('0:3,2:23,1:94,3:117', None, 5, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_TEST_RULES': '30', 'BT3_TAG_TRACE': '1'}),
    # a CPU teammate already on its way to revive a fallen ally when the scene takes it as the partner
    'revive_scene': ('0:3,2:23,1:94,3:117', 'two_ki', 1, {'BT3_TAG_ROSTER': '3,1', 'down': 1, 'BT3_TAG_TRACE': '1',
                     'settings': ('tag_cpu_revive=2',)}),
    'cost_ki': ('0:3,2:23,1:94', 'two_ki', 4, {'BT3_TAG_PLAY': '3', 'BT3_TAG_VIEWS': '1', 'opts': '3,0,1,-1'}),
    'ko_mid_plan': ('0:3,2:23,1:94,3:117', 'two_ki', 6, {'BT3_TAG_ROSTER': '2,2'}),
    'second_team_offer': ('0:3,2:23,1:94,3:1,4:22', 'two_ki', 7, {'BT3_TAG_ROSTER': '2,3'}),
    'pause_mid_plan': ('0:3,2:23,1:94', 'two_ki', 8),
    'split_two': ('0:3,2:23,3:94,1:117', 'two_ki', 1, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_PLAY': '2', 'BT3_TAG_VIEWS': '2', 'roles': '0,2,3'}),
    'split_four': ('0:3,2:23,1:94,3:117', 'two_ki', 1, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_PLAY': '4', 'BT3_TAG_VIEWS': '4'}),
    'split_four_shared': ('0:3,2:23,1:94,3:117', 'two_ki', 1, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_PLAY': '4', 'BT3_TAG_VIEWS': '4'}),
    # The team chase (src/battle/tag_chase_test.c): the opener's blow-away hit, then the chain plays to its finisher.
    # Player-led (P1 opens, a CPU teammate), CPU-led (everyone CPU), each chase filling the meter, a missed prompt,
    # Team Chase off, two players on one team in two views.
    'chase_player': ('0:3,2:23,1:94', None, 20, {'BT3_TAG_PLAY': '1', 'timeout': 420}),
    'chase_cpu': ('0:3,2:23,1:94', None, 20, {'timeout': 420}),
    'chase_gain': ('0:3,2:23,1:94', None, 20, {'BT3_TAG_PLAY': '1', 'settings': ('tag_chase_meter=0',), 'timeout': 420}),
    'chase_missed': ('0:3,2:23,1:94', None, 21, {'BT3_TAG_PLAY': '1', 'timeout': 420}),
    'chase_off': ('0:3,2:23,1:94', None, 20, {'BT3_TAG_PLAY': '1', 'settings': ('tag_chase=0',), 'timeout': 420}),
    'chase_split': ('0:3,2:23,1:94,3:117', None, 20, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_PLAY': '2', 'BT3_TAG_VIEWS': '2',
                                                      'BT3_TAG_COOP': '1', 'timeout': 420}),
    'chase_links_five': ('0:3,2:23,1:94', None, 20, {'BT3_TAG_PLAY': '1', 'settings': ('tag_chase_links=5',), 'timeout': 420,
                                                     'force': 2}),
    # (pictures: the players press once a prompt has shown for 0.4 s (two players: 0.2 s), so it is seen with its bar)
    'chase_player_slow': ('0:3,2:23,1:94', None, 20, {'BT3_TAG_PLAY': '1', 'BT3_TAG_CHASE_PRESS_DELAY': '12', 'timeout': 420,
                                                      'force': 2}),
    'chase_large_hud': ('0:3,2:23,1:94', None, 20, {'BT3_TAG_PLAY': '1', 'BT3_TAG_CHASE_PRESS_DELAY': '12', 'timeout': 420,
                                                    'settings': ('tag_chase_large_hud=1',), 'force': 2}),
    'chase_split_slow': ('0:3,2:23,1:94,3:117', None, 20, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_PLAY': '2', 'BT3_TAG_VIEWS': '2',
                                                           'BT3_TAG_COOP': '1', 'BT3_TAG_CHASE_PRESS_DELAY': '6',
                                                           'timeout': 420, 'force': 2}),
}
# Cases that turn the Team Spirit Bomb switch on.
SPIRIT_BOMB = {'team_spirit_bomb', 'team_spirit_bomb_partner_lead', 'team_spirit_bomb_mid'}
BT4 = {
    'bt4_blue_galick_kamehameha': ('0:122,2:35,1:114', 'bt4_blue_galick_kamehameha', 1),
    'bt4_super_galick_pair': ('0:225,2:31,1:114', 'bt4_super_galick_pair', 1),
    'bt4_two_ki': ('0:3,2:23,1:94', 'two_ki', 1),
    'bt4_father_son_kamehameha': ('0:16,2:4,1:114', 'father_son_kamehameha', 1),
    'bt4_accel_dance': ('0:101,2:102,1:3', 'accel_dance', 1),
    'bt4_early_goku_piccolo': ('0:0,2:22,1:77', 'early_goku_piccolo', 1),
    'bt4_ssj3_ssj2_assault': ('0:36,2:6,1:114', 'ssj3_ssj2_assault', 1, {'needs': ('a=260 b=334 c=2 ', 'a=264 b=1024 c=222 ', 'a=263 b=2 c=237 ')}),
    'bt4_ssj3_ssj2_assault_goku_lead': ('0:6,2:36,1:114', 'ssj3_ssj2_assault_goku_lead', 1, {'needs': ('a=260 b=334 c=2 ', 'a=264 b=1024 c=222 ', 'a=263 b=2 c=237 ')}),
    'bt4_ssg_relay': ('0:59,2:68,1:132', 'ssg_relay', 1),
    'bt4_ssg_relay_vegeta_lead': ('0:68,2:59,1:132', 'ssg_relay', 1),
    # Crimson Relay on a small (Kid Buu 117) and a large (92) enemy: the victim stays down, the flip-out clears the ground
    'bt4_ssg_relay_small': ('0:59,2:68,1:117', 'ssg_relay', 1),
    'bt4_ssg_relay_large': ('0:59,2:68,1:92', 'ssg_relay', 1),
    'bt4_ssg_relay_vegeta_lead_small': ('0:68,2:59,1:117', 'ssg_relay', 1),
    'bt4_ssg_relay_vegeta_lead_large': ('0:68,2:59,1:92', 'ssg_relay', 1),
    'bt4_gotenks_fusion': ('0:47,2:45,1:114', 'gotenks_fusion', 1),
    'bt4_gotenks_fusion_trunks_lead': ('0:45,2:47,1:114', 'gotenks_fusion_trunks_lead', 1),
    'bt4_ref_blue': ('0:122,2:35,1:114', None, 11, {'keephp': 1}),
    'bt4_ref_galick': ('0:225,2:31,1:114', None, 11, {'keephp': 1}),
    'bt4_chase_player': ('0:3,2:23,1:114', None, 20, {'BT3_TAG_PLAY': '1', 'timeout': 420}),
    'bt4_chase_cpu': ('0:3,2:23,1:114', None, 20, {'timeout': 420}),
    'bt4_chase_player_slow': ('0:3,2:23,1:114', None, 20, {'BT3_TAG_PLAY': '1', 'BT3_TAG_CHASE_PRESS_DELAY': '12',
                                                          'timeout': 420, 'force': 2}),
    'bt4_chase_split_slow': ('0:3,2:23,1:114,3:117', None, 20, {'BT3_TAG_ROSTER': '2,2', 'BT3_TAG_PLAY': '2', 'BT3_TAG_VIEWS': '2',
                                                               'BT3_TAG_COOP': '1', 'BT3_TAG_CHASE_PRESS_DELAY': '6',
                                                               'timeout': 420, 'force': 2}),
}


def wsl_path(value):
    """A Windows path (C:\\... or C:/...) as the build distribution sees it; anything else unchanged."""
    if len(value) > 2 and value[1] == ':' and value[2] in '\\/':
        return '/mnt/' + value[0].lower() + value[2:].replace('\\', '/')
    return value


def plan_index():
    text = (ROOT / 'src/battle/tag_plan_data.inc').read_text()
    return {m.group(1).lower(): int(m.group(2)) for m in re.finditer(r'#define TAG_PLAN_(\w+) (\d+)', text)
            if m.group(1) not in ('COUNT', 'PAIR_COUNT')}


def run(args, name, spec, index):
    cast, plan, case = spec[:3]
    extra = spec[3] if len(spec) > 3 else {}
    out = pathlib.Path(args.output) / name
    out.mkdir(parents=True, exist_ok=True)
    frames = out / 'frames'
    if args.shots:
        frames.mkdir(exist_ok=True)
        for old in frames.glob('*.ppm'):
            old.unlink()
    settings = out / 'settings.txt'
    settings.write_text('tag_controller_check=0\ntag_extra_intros=0\n' + ''.join(x + '\n' for x in extra.get('settings', ())))
    env = {k: v for k, v in os.environ.items() if not k.startswith('BT3_')}
    if os.environ.get('BT3_TEST_STAGE'):   # (a stage of the caller's choice: sloped ground for the crash checks)
        env['BT3_TEST_STAGE'] = os.environ['BT3_TEST_STAGE']
    if os.environ.get('BT3_HOLD_EXP'):   # (a hold-placement experiment, tag_attack_clips.c)
        env['BT3_HOLD_EXP'] = os.environ['BT3_HOLD_EXP']
    env.update(SDL_AUDIO_DRIVER='dummy', BT3_UPDATE_CHECK='0', BT3_GS=args.renderer, BT3_DEMO='1', BT3_TAG_TEAM='1',
               BT3_TAG_ROSTER='2,1', BT3_TAG_TEST_CAST=cast, BT3_TAG_TEST_TAG_ATTACK=str(case),
               BT3_TAG_TEST_TAG_ATTACK_ARGS='%s,%d,%d,%d,%d,%d,%d,%d,%d,%s,%d,%d,%d' % (extra.get('roles', '0,2,1'), index.get(plan, -1) if plan else extra.get('slot', -1),
                                                                   1 if name in ('shared_camera', 'split_four_shared', 'rumble_teams') else 0, extra.get('keephp', 1),
                                                                   1 if name in SPIRIT_BOMB else 0, extra.get('force', 0),
                                                                   args.shot_every, args.probe_tint, args.probe_burst,
                                                                   extra.get('opts', '0,0,1,-1'), extra.get('lost', 0), extra.get('less', 0), extra.get('down', -1)),
               BT3_SETTINGS=str(settings), BT3_SAVES=str(out / 'saves'), BT3_MENU_ITEM4='0')
    env.update({k: v for k, v in extra.items() if k.startswith('BT3_')})
    if args.renderer == 'none':
        env['BT3_NOSOUND'] = '1'
    else:
        env.update(BT3_WINDOW=args.window, BT3_UNCAPPED='1')
    if args.data:
        env['BT3_DATA'] = str(pathlib.Path(args.data).resolve())
    if args.shots:
        env['BT3_TAG_SHOTS'] = str(frames) + os.sep
    log = out / 'runtime.log'
    with log.open('w') as stream:
        try:
            command = [str(pathlib.Path(args.exe).resolve())]
            if args.wsl:   # the Linux program inside the build distribution, headless
                passed = ['%s=%s' % (k, wsl_path(v)) for k, v in env.items() if k.startswith(('BT3_', 'SDL_'))]
                command = ['wsl.exe', '-d', args.wsl, '--cd', wsl_path(str(ROOT)), '--', 'env', 'BT3_NOSOUND=1'] + \
                    passed + [wsl_path(command[0])]
            r = subprocess.run(command, cwd=ROOT, env=env, stdout=stream,
                               stderr=subprocess.STDOUT, timeout=max(args.timeout, extra.get('timeout', 0)))
            code = r.returncode
        except subprocess.TimeoutExpired:
            code = 124
    text = log.read_text(errors='replace')
    ok = code == 0 and 'PASS check=99' in text and 'FAIL' not in text
    ok = ok and not any(word in text for word in extra.get('silent', ()))   # (words this case's log must not hold)
    ok = ok and all(word in text for word in extra.get('needs', ()))   # (trace words this case's log must hold)
    fails = re.findall(r'FAIL check=(\d+)', text)
    events = [l for l in text.splitlines() if l.startswith('tagattack event=9') or
              re.match(r'tagattack event=74(0[5-9]|1[0-2]) ', l)]   # (the team chase's results)
    if args.shots:
        try:
            sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
            import ppm_frames
            ppm_frames.convert(frames, fps=30 // args.shot_every if 30 % args.shot_every == 0 else 10)
        except Exception as exc:  # pictures are a by-product; the checks decide
            print('  pictures not converted:', exc)
    print(('PASS' if ok else 'FAIL'), name, 'exit', code, ('failed checks ' + ','.join(fails)) if fails else '',
          flush=True)
    for l in events:
        print('   ', l)
    return ok


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--exe', default=str(ROOT / 'port/build/bt3.exe'))
    p.add_argument('--data')
    p.add_argument('--bt4', action='store_true')
    p.add_argument('--case', action='append')
    p.add_argument('--renderer', default='none', choices=['none', 'gpu'])
    p.add_argument('--window', default='800x450')
    p.add_argument('--shots', action='store_true')
    p.add_argument('--shot-every', type=int, default=3, help='a picture every n-th scene update (1 = 30 per second)')
    p.add_argument('--probe-burst', type=int, default=0, help='bit 1/2: leave out the large/small blast of bursts')
    p.add_argument('--probe-tint', type=int, default=0, help='1: every effect primitive green during the scene; 2: coloured by owner')
    p.add_argument('--timeout', type=int, default=150)
    p.add_argument('--output', default=str(ROOT / 'port/build/tag-attack-runtime'))
    p.add_argument('--wsl', help='run the Linux program (--exe) in this WSL distribution, headless')
    args = p.parse_args()
    cases = BT4 if args.bt4 else BT3
    names = args.case or [n for n in cases if not (len(cases[n]) > 3 and cases[n][3].get('force'))]
    index = plan_index()
    results = [run(args, n, cases[n], index) for n in names]
    print('%d of %d cases passed' % (sum(results), len(results)))
    sys.exit(0 if all(results) else 1)


if __name__ == '__main__':
    main()
