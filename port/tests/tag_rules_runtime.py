"""Mod Settings battle rules in the real game (src/battle/tag_rules_test.c, BT3_TAG_TEST_RULES).

  --case rules     headless 2v2 with one player: friendly fire (the rule and a real melee hit on a teammate, and
                   none with it off), keep target, taunt button, darkening, health handicap through the parameter
                   loader, a CPU teammate that dashes to the fallen player and revives it.
  --case pictures  rendered: the revival prompt without and with enough blast stocks, messages in their usual
                   places and under the health bar (writes PNGs; look at them).
  --case update    rendered: the update notice with stand-in answers (no network).
Results under port/build/tag-rules/."""
import argparse, os, re, subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--case', choices=('rules', 'pictures', 'update', 'rumble', 'rumble-stun', 'rumble-shots', 'tower',
                                  'revive', 'revive-clips', 'tally', 'ask', 'ff', 'send', 'split', 'split3', 'teams',
                                  'clips', 'rumble-pictures', 'split-send', 'cpulevel', 'tally2', 'pmelee'),
               default='rules')
p.add_argument('--bt4', action='store_true')
p.add_argument('--under', action='store_true', help='messages under the health bar (tag_message_position=1)')
p.add_argument('--calib', help='marks file of an earlier run of the same scene (pictures without a first run)')
p.add_argument('--only', help='clips: level,above,wall,high')
p.add_argument('--tag', default='', help='output folder suffix')
p.add_argument('--lang', default='en')
p.add_argument('--exe', default='port/build/bt3.exe' if os.name == 'nt' else 'port/build/bt3_64')
a = p.parse_args()
game = 'bt4' if a.bt4 else 'bt3'
out = root / 'port/build/tag-rules' / (f'{a.case}-{game}-{a.lang}' + ('-under' if a.under else '') + a.tag)
out.mkdir(parents=True, exist_ok=True)


def run(name, mode, settings='', frame=0, extra=None, timeout=150):
    env = {k: v for k, v in os.environ.items() if not k.startswith('BT3_')}
    (out / f'{name}.settings').write_text('tag_controller_check=0\ntag_extra_intros=0\n' + settings)
    env.update(BT3_DEMO='1', BT3_TAG_TEAM='1', BT3_TAG_PLAY='1', BT3_TAG_ROSTER='2,2', BT3_UPDATE_CHECK='0',
               BT3_SETTINGS=str(out / f'{name}.settings'), BT3_SAVES=str(out / 'saves'), BT3_MENU_LANG=a.lang,
               BT3_TAG_TEST_RULES=str(mode), SDL_AUDIO_DRIVER='dummy', BT3_NOSOUND='1')
    if frame:
        shot = out / f'{name}.ppm'
        shot.unlink(missing_ok=True)
        env.update(BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0', BT3_UI_SHOT=f'{frame}:{shot.as_posix()}')
    else:
        env.update(BT3_GS='none', BT3_UNCAPPED='1')
    if a.bt4:
        env['BT3_DATA'] = str(root / 'gamedata-bt4')
    for k, v in (extra or {}).items():
        if v is None:
            env.pop(k, None)
        else:
            env[k] = v
    log = out / f'{name}.log'
    with log.open('wb') as f:
        proc = subprocess.Popen([str(root / a.exe)], cwd=root, env=env, stdout=f, stderr=subprocess.STDOUT)
        try:
            code = proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            proc.kill(); proc.wait(); code = 124
            if frame and (out / f'{name}.ppm').exists():
                code = 0  # a picture case ends when its picture is written
    if frame:
        ppm = out / f'{name}.ppm'
        if ppm.exists():
            from PIL import Image
            Image.open(ppm).save(out / f'{name}.png')
    return code, log.read_text(errors='replace')


if a.case == 'rules':
    code, text = run('rules', 1)
    for ff, mode in (('on', 6), ('off', 7)):
        c2, t2 = run('ff-' + ff, mode, timeout=150)
        print('\n'.join(l for l in t2.splitlines() if 'kind=11' in l or 'kind=15' in l)[-900:])
        print('PASS' if c2 == 0 and f'PASS check={5010 + mode}' in t2 else 'FAIL', 'friendly fire', ff)
    checks = (5000, 5001, 5002, 5003, 5004, 5005, 5006, 5019, 5020, 5021, 5030, 5031, 5040, 5041, 99)
    missing = [c for c in checks if f'PASS check={c}' not in text]
    fails = re.findall(r'FAIL check=(\d+)', text)
    print('\n'.join(l for l in text.splitlines() if 'tagrules' in l)[-3000:])
    assert code == 0 and not missing and not fails, (code, missing, fails, out)
    print('PASS rules: friendly fire, keep target, taunt, darkening, health handicap, CPU revive', out)
elif a.case == 'pictures':
    for name, mode, settings in (('poor-usual', 2, ''), ('poor-under', 2, 'tag_message_position=1\n'),
                                 ('rich-usual', 3, ''), ('rich-under', 3, 'tag_message_position=1\n'),
                                 ('rich-cost1', 3, 'tag_revive_stocks=1\n')):
        code, text = run(name, mode, settings, frame=900, timeout=90)
        print(name, 'picture' if (out / f'{name}.png').exists() else 'NO PICTURE', code)
elif a.case in ('rumble', 'rumble-stun'):
    stun = a.case == 'rumble-stun'
    code, text = run(a.case, 5 if stun else 4, 'tag_rumble_entry_seconds=10\ntag_rumble_min_field=2\n' +
                     ('tag_rumble_elimination=2\n' if stun else ''), extra=dict(BT3_TAG_TRACE='1', BT3_TAG_MENU_TEST='main'), timeout=240)
    trace = lambda page: [tuple(map(int, m)) for m in re.findall(r'page=%d state=(-?\d+),(-?\d+),(-?\d+),(-?\d+),(-?\d+)' % page, text)]
    setup, entries, outs, wins = trace(70), trace(72), trace(71), trace(73)
    print('setup', setup, '\nentries', len(entries), entries[-3:], '\neliminations', len(outs), '\nwinner', wins)
    assert setup, ('no rumble set up', out)
    start, total = setup[-1][0], setup[-1][1]
    assert len(entries) == total - start, ('every entrant must enter', len(entries), total - start, out)
    assert len(outs) == total - 1 and wins, ('all but one eliminated, a winner', len(outs), wins, out)
    assert len({e[1] for e in entries} | set(range(start))) == total, ('distinct entrants', out)
    assert sum(1 for o in outs if o[2] >= 0) >= total // 2, ('eliminations credited', out)
    if stun:
        assert 'PASS check=5050' in text, ('KO only stuns with ring-outs only', out)
    assert 'FAIL check' not in text, out
    print('PASS', a.case, f'{total} entrants ({start} at the start), winner entrant {wins[-1][0]}', out)
elif a.case == 'rumble-shots':
    shots = out / 'shots'
    shots.mkdir(exist_ok=True)
    code, text = run('rumble-shots', 4, 'tag_rumble_entry_seconds=10\ntag_rumble_min_field=2\n', frame=0,
                     extra=dict(BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0', BT3_SHOT='45',
                                BT3_SHOT_FROM='300', BT3_SHOT_TO='3600', BT3_SHOT_DIR=str(shots)), timeout=150)
    from PIL import Image
    for ppm in sorted(shots.glob('*.ppm')):
        Image.open(ppm).save(ppm.with_suffix('.png'))
        ppm.unlink()
    print('rumble shots', len(list(shots.glob('*.png'))), shots)
elif a.case in ('revive', 'revive-clips'):
    # A CPU teammate travels to the fallen player by its own movement and revives it: same level (8), from high above (9).
    for mode, label in ((8, 'level'), (9, 'above')):
        extra = dict(BT3_TAG_TRACE='1')
        if a.case == 'revive-clips':
            shots = out / f'clip-{label}'
            shots.mkdir(exist_ok=True)
            extra.update(BT3_GS='gpu', BT3_WINDOW='960x720', BT3_FULLSCREEN='0', BT3_SHOT='8', BT3_SHOT_FROM='200',
                         BT3_SHOT_TO='2600', BT3_SHOT_DIR=str(shots))
        code, text = run(f'revive-{label}', mode, 'tag_extra_intros=0\n', extra=extra, timeout=200)
        print('\n'.join(l for l in text.splitlines() if 'tagrules kind=' in l and ' kind=1 ' not in l)[-1500:])
        if a.case == 'revive-clips':
            from PIL import Image
            for ppm in sorted(shots.glob('*.ppm')):
                Image.open(ppm).save(ppm.with_suffix('.png')); ppm.unlink()
        ok = f'PASS check={5040 + mode}' in text
        print('PASS' if ok else 'FAIL', 'CPU revive', label, out)
elif a.case == 'tally':
    # F12a: who goes to revive, by itself, over 12 falls, at CPU level 0 and 4 ("Sometimes").
    for mode, label in ((10, 'level-0'), (11, 'level-4')):
        code, text = run(f'tally-{label}', mode, 'tag_extra_intros=0\n',
                         extra=dict(BT3_TAG_PLAY=None, BT3_TAG_ROSTER='5,5'), timeout=240)
        falls = [tuple(map(int, m)) for m in re.findall(r'tagrules kind=20 a=(\d+) b=(\d+) c=(\d+)', text)]
        rolls = [tuple(map(int, m)) for m in re.findall(r'tagrules kind=6 a=(\d+) b=(\d+) c=(\d+)', text)]
        revived = re.findall(r'tagteam: revived actor=(\d+) helper=(\d+)', text)
        went = [r for r in rolls if r[2] >= 10000]
        waits = []
        for f in falls:  # seconds from the fall to the first decision to go for that body
            later = [w for w in went if w[1] == f[1]]
            fr = [re.search(r'kind=20 a=%d ' % f[0], text)]
        print(f'{label}: falls {len(falls)}, rolls {len(rolls)}, went by itself {len(went)}, revived {len(revived)}, '
              f'mean chance {sum(min(r[2], 10000 + r[2]) % 10000 for r in rolls) / max(1, len(rolls)):.0f}/1000, exit {code}')
elif a.case == 'ask':
    code, text = run('ask', 12, 'tag_extra_intros=0\n', extra=dict(BT3_TAG_TRACE='1'), timeout=150)
    print('\n'.join(l for l in text.splitlines() if 'tagrules kind=' in l)[-800:])
    print('PASS' if 'PASS check=5060' in text else 'FAIL', 'ask a CPU teammate to revive', out)
elif a.case in ('ff', 'send', 'split', 'split3', 'split-send', 'teams', 'clips'):
    # Proof scenes (src/battle/tag_rules_test.c modes 6/7, 8/9/16/17, 13, 14, 15). Scenes with pictures run twice with
    # the GPU renderer: the first run finds the frames of the scene marks (tagrules kind=30), the second takes the
    # window's pictures there (BT3_UI_SHOTS: with the mod's HUD) or a picture every second frame (BT3_SHOT: the
    # game's own frame, for clips). --calib reuses an earlier run's marks (same scene, other language / HUD option).
    import json
    from PIL import Image

    def marks(text):
        return [tuple(map(int, m)) for m in re.findall(r'tagrules kind=30 a=(-?\d+) b=(-?\d+) c=(-?\d+)', text)]

    def first(ms, what):
        return next((f for w, f, v in ms if w == what), None)

    def pictures(name, mode, settings, extra, wanted):
        """wanted: [(label, mark, frames after it)]"""
        calib = out / f'{name}-marks.json'
        if a.calib and Path(a.calib).exists():
            ms = [tuple(m) for m in json.loads(Path(a.calib).read_text())]
        else:
            code, text = run(name + '-pass1', mode, settings, extra=dict(extra, BT3_GS='gpu', BT3_WINDOW='1280x720',
                             BT3_FULLSCREEN='0', BT3_TAG_TRACE='1'), timeout=300)
            ms = marks(text)
        calib.write_text(json.dumps(ms))
        frames = []
        for label, what, after in wanted:
            f = first(ms, what)
            if f is not None:
                frames.append((f + after, label))
        frames.sort()
        prefix = (out / f'{name}-').as_posix()
        code, text = run(name, mode, settings, extra=dict(extra, BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0',
                         BT3_TAG_TRACE='1', BT3_UI_SHOTS=','.join(str(f) for f, _ in frames) + ':' + prefix), timeout=300)
        ms2 = marks(text)
        for f, label in frames:
            ppm = out / f'{name}-{f}.ppm'
            if ppm.exists():
                Image.open(ppm).save(out / f'{name}-{label}.png'); ppm.unlink()
        drift = [(w, f2 - f1) for (w, f1, _), (w2, f2, _) in zip(ms, ms2) if w == w2]
        print(name, 'marks', ms2, 'drift from the frames used', drift)
        return code, text

    def verdict(text, checks):
        got = {c: ('PASS' if f'PASS check={c}' in text else 'FAIL' if f'FAIL check={c}' in text else 'none') for c in checks}
        print('checks', got)
        return all(v == 'PASS' for v in got.values())

    tag = 'tag_extra_intros=0\n' + ('tag_message_position=1\n' if a.under else '')
    if a.case == 'ff':
        for mode, label in ((6, 'on'), (7, 'off')):
            code, text = run('ff-' + label, mode, '', extra=dict(BT3_TAG_TRACE='1', BT3_TAG_HIT_TRACE='1'), timeout=200)
            print('\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=1[145] |taghit ', l)))
            ok = verdict(text, (5010 + mode, 5020 + mode, 5030 + mode, 99))
            print('PASS' if ok else 'FAIL', 'friendly fire', label, '(melee, ki blast)')
            if a.only and label in a.only.split(','):
                # a clip of the scene (the game's own frames, every frame = 30 per second)
                code, text = run('ff-' + label + '-pass1', mode, '', extra=dict(BT3_TAG_TRACE='1', BT3_GS='gpu',
                                 BT3_WINDOW='1280x720', BT3_FULLSCREEN='0'), timeout=300)
                ms = marks(text)
                shots = out / f'clip-ff-{label}'
                shots.mkdir(exist_ok=True)
                for old in shots.glob('*'):
                    old.unlink()
                code, text = run('ff-' + label + '-clip', mode, '', extra=dict(BT3_TAG_TRACE='1', BT3_GS='gpu',
                                 BT3_WINDOW='1280x720', BT3_FULLSCREEN='0', BT3_SHOT='1', BT3_SHOT_FROM=str(first(ms, 40) - 5),
                                 BT3_SHOT_TO=str((first(ms, 42) or first(ms, 40) + 380) + 10), BT3_SHOT_DIR=str(shots)), timeout=600)
                print('clip', label, marks(text), len(list(shots.glob('*.ppm'))), 'frames', shots)
    elif a.case == 'send':
        code, text = pictures('send', 13, tag, dict(BT3_TAG_ROSTER='4,4'),
                              [('target-none', 10, 40), ('refused', 11, 30), ('offer', 12, 60), ('sent', 13, 20),
                               ('travel', 13, 120), ('revived', 14, 20)])
        print('\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=(3[0-3]|7|8) ', l) or 'revived' in l))
        ok = verdict(text, (5070, 5071, 5072, 5073, 5074, 99))
        print('PASS' if ok else 'FAIL', 'send a teammate', out)
    elif a.case in ('split', 'split3', 'split-send'):
        extra = dict(BT3_TAG_PLAY='2', BT3_TAG_COOP='1')
        extra.update(BT3_TAG_TEAMS='3,2,2', BT3_TAG_ROSTER=None) if a.case == 'split3' else extra.update(BT3_TAG_ROSTER='3,3')
        code, text = pictures(a.case, 20 if a.case == 'split-send' else 14, tag, extra, [('prompts', 21, 20), ('asked', 22, 20), ('travel', 22, 90),
                                                       ('revived', 23, 20)])
        print('\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=(3[0-9]|7|8) ', l) or 'revived' in l))
        ok = verdict(text, (5080, 5081, 5082, 5083, 99))
        print('PASS' if ok else 'FAIL', a.case, out)
    elif a.case == 'teams':
        for teams in ('2,2,2', '2,2,2,2,2'):
            extra = dict(BT3_TAG_TEAMS=teams, BT3_TAG_TEAMS_TIME='0', BT3_TAG_PLAY=None, BT3_TAG_TRACE='1')
            if a.only:  # a picture every third frame (BT3_SHOT) from the first fall on
                shots = out / ('clip-teams-%d' % (teams.count(',') + 1))
                shots.mkdir(exist_ok=True)
                for old in shots.glob('*'):
                    old.unlink()
                extra.update(BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0', BT3_SHOT='3', BT3_SHOT_FROM='600',
                             BT3_SHOT_TO='2400', BT3_SHOT_DIR=str(shots))
            code, text = run('teams-%d' % (teams.count(',') + 1), 15, 'tag_extra_intros=0\n', extra=extra, timeout=400)
            went = re.findall(r'tagrules kind=6 a=(\d+) b=(\d+) c=(1\d{4})', text)
            rolls = re.findall(r'tagrules kind=6 ', text)
            print('\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=(37|20|38) ', l) or 'revived' in l))
            ok = verdict(text, (5090, 5091, 99)) and len(went) >= 2
            print('PASS' if ok else 'FAIL', f'{teams}: rolls {len(rolls)}, went by itself {went}')
    else:  # clips
        for mode, label in ((8, 'level'), (9, 'above'), (16, 'wall'), (17, 'high')):
            if a.only and label not in a.only.split(','):
                continue
            extra = dict(BT3_TAG_TRACE='1')
            code, text = run(f'clip-{label}-pass1', mode, 'tag_extra_intros=0\n',
                             extra=dict(extra, BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0'), timeout=300)
            ms = marks(text)
            start, end = first(ms, 1), first(ms, 3)
            print(label, 'pass 1 marks', ms, '\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=(17|19) ', l)))
            if start is None:
                print('FAIL', label, 'no fall', out); continue
            shots = out / f'clip-{label}'
            shots.mkdir(exist_ok=True)
            for old in shots.glob('*'):
                old.unlink()
            code, text = run(f'clip-{label}', mode, 'tag_extra_intros=0\n',
                             extra=dict(extra, BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0', BT3_SHOT='1',
                                        BT3_SHOT_FROM=str(start - 20), BT3_SHOT_TO=str((end or start + 1200) + 90),
                                        BT3_SHOT_DIR=str(shots)), timeout=600)
            print('\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=(1[3-9]|[2-5]) ', l))[-6000:])
            print('marks', marks(text))
            ok = verdict(text, (5040 + mode, 99))
            print('PASS' if ok else 'FAIL', 'CPU revive clip', label, len(list(shots.glob('*.ppm'))), 'frames', shots)
elif a.case == 'rumble-pictures':
    # Royal Rumble HUD (next entrant timer, entrant / elimination banners, field count) and the results board, in
    # pictures of the window (BT3_UI_SHOTS). The first run finds the frames of the rumble traces (tagmenu frame=...).
    from PIL import Image
    settings = 'tag_rumble_entry_seconds=10\ntag_rumble_min_field=2\n'
    extra = dict(BT3_TAG_TRACE='1', BT3_TAG_MENU_TEST='main', BT3_GS='gpu', BT3_WINDOW='1280x720', BT3_FULLSCREEN='0')
    # (draw= is the window's picture count, the frame BT3_UI_SHOTS counts; frame= is the menu's own clock)
    page = lambda text, n: [int(f) for f in re.findall(r'tagmenu frame=\d+ page=%d .*draw=(\d+)' % n, text)]
    code, text = run('rumble-pass1', 4, settings, extra=extra, timeout=150)
    entries, outs, wins = page(text, 72), page(text, 71), page(text, 73)
    print('pass 1: entries', entries, 'eliminations', outs, 'winner', wins)
    wanted = []
    if outs: wanted += [(outs[0] - 60, 'timer'), (outs[0] + 15, 'out')]
    if entries: wanted += [(entries[0] + 10, 'enters'), (entries[len(entries) // 2] + 10, 'enters-mid')]
    if len(outs) > 4: wanted += [(outs[-3] + 15, 'out-late')]
    if wins: wanted += [(wins[0] - 20, 'last'), (wins[0] + 90, 'end-3s'), (wins[0] + 240, 'end-8s'), (wins[0] + 450, 'end-15s')]
    wanted.sort()
    prefix = (out / 'rumble-').as_posix()
    code, text = run('rumble-pictures', 4, settings, timeout=150,
                     extra=dict(extra, BT3_UI_SHOTS=','.join(str(f) for f, _ in wanted) + ':' + prefix))
    for f, label in wanted:
        ppm = out / f'rumble-{f}.ppm'
        if ppm.exists():
            Image.open(ppm).save(out / f'rumble-{label}.png'); ppm.unlink()
    print('pass 2: entries', page(text, 72), 'eliminations', page(text, 71), 'winner', page(text, 73), 'pictures', out)
elif a.case == 'cpulevel':
    # F4a live: allies at level 1, enemies at level 4 (menu levels; 0 = game default), roster 3,3 with P1.
    for label, settings in (('default', ''), ('allies1-enemies4', 'tag_cpu_level_allies=2\ntag_cpu_level_enemies=5\n')):
        code, text = run('cpulevel-' + label, 21, settings, extra=dict(BT3_TAG_ROSTER='3,3'), timeout=120)
        rows = [tuple(map(int, m)) for m in re.findall(r'tagrules kind=40 a=(\d+) b=(\d+) c=(-?\d+)', text)]
        print(label, settings.replace('\n', ' '))
        for actor, tp, lv in rows[:len(rows) // 2 or len(rows)]:
            print(f'  actor {actor} team {tp // 10} {"player" if tp % 10 else "CPU"}: member level {lv // 1000}, AI level {lv % 1000}')
        print('PASS' if 'PASS check=99' in text else 'FAIL', label)
elif a.case == 'tally2':
    # F12a tally on clear floor: 24 falls per run; Sometimes / Often at level 0 and the top level.
    for mode, label in ((22, 'sometimes-level0'), (23, 'sometimes-top'), (24, 'often-level0'), (25, 'often-top')):
        code, text = run('tally2-' + label, mode, 'tag_extra_intros=0\n',
                         extra=dict(BT3_TAG_TEAMS='5,4,1', BT3_TAG_TEAMS_TIME='0', BT3_TAG_PLAY=None), timeout=600)
        lines = text.splitlines()
        fall, cond, rolls = -1, {}, []
        decisions, revived = [], []
        for l in lines:
            m = re.search(r'tagrules kind=(\d+) a=(-?\d+) b=(-?\d+) c=(-?\d+)', l)
            if not m:
                continue
            k, x, y, z = map(int, m.groups())
            if k == 20: fall = x
            elif k == 22: cond[(x // 10, x % 10)] = (y, z)
            elif k == 6 and fall >= 0: rolls.append((fall, x, z % 10000, z >= 10000) + cond.get((fall, x), (0, 0)))
            elif k == 23: decisions.append((x, y, z))
            elif k == 24: revived.append((x, y))
        went = [r for r in rolls if r[3]]
        mean = lambda v: sum(v) / len(v) if v else 0
        by = lambda key: {v: (round(mean([r[2] for r in rolls if key(r) == v])), len([r for r in rolls if key(r) == v]),
                              len([r for r in went if key(r) == v])) for v in sorted({key(r) for r in rolls})}
        print(f'{label}: falls {len(revived)}, rolls {len(rolls)}, went by itself {len(went)} '
              f'({100 * len(went) / max(1, len(rolls)):.0f}% of rolls), revived {len([r for r in revived if r[1] >= 0])}, '
              f'mean chance {mean([r[2] for r in rolls]):.0f}/1000, decision after {mean([d[2] for d in decisions]) / 30:.1f} s '
              f'(min {min([d[2] for d in decisions], default=0) / 30:.1f}, max {max([d[2] for d in decisions], default=0) / 30:.1f}), '
              f'exit {code}')
        print('   by distance (mean chance, rolls, went):', by(lambda r: r[4]))
        print('   by health %:', by(lambda r: r[5]))
elif a.case == 'pmelee':
    code, text = run('pmelee', 26, '', extra=dict(BT3_TAG_TRACE='1', BT3_TAG_HIT_TRACE='1'), timeout=120)
    print('\n'.join(l for l in text.splitlines() if re.search(r'tagrules kind=2[678] |taghit|check=', l)))
elif a.case == 'tower':
    print('use port/tests/tag_challenge_runtime.py --index <tower index> (the towers follow the authored presets)')
else:
    code, text = run('update', 0, '', frame=420, timeout=60,
                     extra=dict(BT3_TAG_RELEASE='beta.6', BT3_TAG_UPDATE_LATEST='v0.1.0-beta.7'))
    print('update', 'picture' if (out / 'update.png').exists() else 'NO PICTURE', code)
