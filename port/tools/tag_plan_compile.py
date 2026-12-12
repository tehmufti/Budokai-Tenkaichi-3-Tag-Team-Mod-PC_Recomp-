"""Tag attack plans: compile the plan JSON files into C tables for the native player.

The JSON files in port/data/tag_plans are the single source. The same files drive the offline animatic of the
PCSX2 version (PLAN-SCHEMA v1). This tool turns them into src/battle/tag_plan_data.inc, which
src/battle/tag_plan.c includes. Anything the native player cannot do yet is left out with a printed warning,
never reinterpreted silently.

    python port/tools/tag_plan_compile.py            # write the tables
    python port/tools/tag_plan_compile.py --check    # exit 1 when the tables are out of date

port/data/tag_plans/registry.json names the plans the game uses: the four general variants and the pair
specials (with the plan to use for each fighter who dashed in)."""
import copy
import json
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
PLANS = ROOT / 'port/data/tag_plans'
OUT = ROOT / 'src/battle/tag_plan_data.inc'

ROLES = ('lead', 'partner', 'victim')
EASES = {'linear': 0, 'smooth': 1, 'out': 2, 'in': 3}
SYMBOLIC = {'flight_idle': -1, 'victory': -2, 'charge': -3, 'charge_start': -4,
            'beam_start': -10, 'beam_charge': -11, 'beam_release': -12, 'beam_windup': -12,
            'beam_fire': -13, 'beam_end': -14}
SFX_IDS = {21, 24, 30, 31, 51, 71, 73}
CUE = {'hit': 1, 'sfx': 2, 'voice': 3, 'shake': 4, 'hitstop': 5, 'flash': 6, 'aura': 7, 'vanish': 8,
       'beam': 9, 'burst': 10, 'crash': 11, 'face': 12, 'trail': 13, 'speedlines': 14, 'hold': 15, 'look': 16,
       'sphere': 17, 'weapon': 18, 'nelson': 19, 'attach': 20, 'swap': 21, 'charge': 40}
MUZZLES = {'auto': 0, 'marker': 0, 'mid': 1, 'right': 2, 'left': 3, 'tips': 4, 'tips_left': 5}
FACES = {'neutral': 0, 'shout': 1, 'strain': 2, 'pain': 3, 'dazed': 4, 'defeated': 5, 'smile': 6, 'surprised': 7}
IGNORED_CUES = {}
# Voice cues: "line" a character voice line (40..99 of the game's shared voice table), "named" per disc the
# technique call (83..92) of the characters whose own technique this is. One fighter speaks at most every VOICE_GAP
# frames and never the same line twice in a row; two lines start at least VOICE_APART frames apart (a cue that
# breaks this is left out with a warning). An older cue without "line": a dash kiai by turns, a shout the ki
# blast release shout.
VOICE_GAP, VOICE_APART = 45, 15
LEGACY_EXERT, LEGACY_SHOUT = (78, 79), 80
DISCS = {'bt3': 1, 'bt4': 2}
# Clip sources (segment "source"): 0 a clip of a bank (the fighter's own, the common clips, or a donor
# character's bank retargeted), 1 an uncompressed entry of a donor model's package, 2 a hold clip of the
# Goku + Piccolo special (the donor's matched clips with the authored grip applied per frame).
SRC_BANK, SRC_MESH, SRC_HOLD, SRC_NELSON = 0, 1, 2, 3
# Clip family "aimdown:<part>": the fighter's own beam block aimed down (fire clip + offset + 14).
AIMDOWN = {'start': -20, 'charge': -21, 'release': -22, 'fire': -23}
# Clip family "android:<id>": Android 17's two-person ultimate. 352-361 are clips of 17's bank (101), 414-416 are
# Android 18's helper poses (uncompressed entries 29-31 of her model package, 102). The disc marks the impacts
# of this scene with impact-class events, not hit windows: the contacts (source frame, striking limb node mask)
# are given here, as the animatic's provider gives them.
ANDROID_MESH = {414: 29, 415: 30, 416: 31}
RIGHT_ARM, LEFT_ARM, RIGHT_LEG, LEFT_LEG = 0x80, 0x400, 0x4, 0x2
ANDROID_CONTACTS = {352: [(19, LEFT_ARM)], 354: [(72, RIGHT_ARM), (85, LEFT_ARM)], 414: [(58, LEFT_LEG), (95, LEFT_ARM)],
                    355: [(44, LEFT_ARM)], 415: [(59, LEFT_ARM)]}
SPECIAL_HOLD = range(1100, 1105)
SPECIAL_HELD = range(1110, 1115)


class PlanError(ValueError):
    pass


def voice_rules(cues, warn):
    """No spam and no talking over each other (see VOICE_GAP): the cue rows kept, sorted as given."""
    last, kept, previous = {}, [], None
    for c in cues:
        if c['type'] != CUE['voice']:
            kept.append(c)
            continue
        lines = {c['id']} | {v for _, _, v in c['voice']}
        if previous is not None and c['t'] - previous < VOICE_APART:
            warn(f'voice line at t {c["t"]} left out: it would start with the one at t {previous}')
            continue
        who = (c['role'], c.get('speaker'))
        if who in last:
            at, said = last[who]
            if c['t'] - at < VOICE_GAP:
                warn(f'voice line at t {c["t"]} left out: the same fighter spoke at t {at} (1.5 s apart)')
                continue
            if said & lines - {0}:
                warn(f'voice line at t {c["t"]} left out: the same line as at t {at}')
                continue
        last[who] = (c['t'], lines)
        previous = c['t']
        kept.append(c)
    return kept


def frame_ref(v, what, name):
    """(kind, hit index, value): 0 number, 1 "end", 2 "hitK+N"."""
    if v == 'end':
        return (1, 0, 0.0)
    if isinstance(v, str):
        m = re.fullmatch(r'hit(\d*)\s*([+-]\s*\d+(?:\.\d+)?)?', v.strip())
        if not m:
            raise PlanError(f'{name}: {what} {v!r}')
        k = int(m.group(1) or 1)
        off = float(m.group(2).replace(' ', '')) if m.group(2) else 0.0
        return (2, k - 1, off)
    return (0, 0, float(v))


def point(spec, warn, where):
    """(kind, weight of lead, partner, victim, bone, x, y, z): kind 0 a fixed point, 1 the weighted mean of the roles'
    bone (one role, or a "mid" list in which a repeated role counts more) plus the offset."""
    if isinstance(spec, dict):
        off = [float(x) for x in spec.get('offset', [0, 0, 0])]
        bone = int(spec.get('bone', 17))
        w = [0, 0, 0]
        for r in (spec['mid'] if 'mid' in spec else [spec['actor']]):
            w[ROLES.index(r)] += 1
        return (1, *w, bone, *off)
    return (0, 0, 0, 0, 0, float(spec[0]), float(spec[1]), float(spec[2]))


def _rewrite_fusion(obj):
    if isinstance(obj, dict):
        out = {}
        for k, v in obj.items():
            if k in ('actor', 'role', 'by', 'on', 'to') and v == 'fusion':
                out[k] = 'lead'
            elif k == 'mid' and isinstance(v, list):
                out[k] = ['lead' if x == 'fusion' else x for x in v]
            else:
                out[k] = _rewrite_fusion(v)
        return out
    if isinstance(obj, list):
        return [_rewrite_fusion(x) for x in obj]
    return obj


def _seg_dict(raw):
    return dict(zip(('anim', 'start', 'end', 'duration'), raw)) if isinstance(raw, list) else dict(raw)


def _trim_seg(d, keep_from, keep_to, seg_t0, seg_dur):
    """Sub-interval [keep_from, keep_to) within [seg_t0, seg_t0 + seg_dur)."""
    out = dict(d)
    new_dur = keep_to - keep_from
    out['duration'] = new_dur
    s, e = out.get('start', 0), out.get('end', 'end')
    if isinstance(s, (int, float)) and isinstance(e, (int, float)) and seg_dur > 0:
        u0 = (keep_from - seg_t0) / float(seg_dur)
        u1 = (keep_to - seg_t0) / float(seg_dur)
        out['start'] = s + (e - s) * u0
        out['end'] = s + (e - s) * u1
    if keep_from > seg_t0:
        out['blend'] = 0
    return out


def _splice_fusion(plan):
    fighters = plan['fighters']
    f_entry = next((f for f in fighters if f['role'] == 'fusion'), None)
    if f_entry is None:
        return plan, -1
    plan = copy.deepcopy(plan)
    fusion_chara = int((plan.get('cast') or {}).get('fusion', -1))
    swaps = [c for c in plan.get('cues', ()) if c.get('cue') == 'swap']
    t_in = next((int(c['t']) for c in swaps if c.get('show') == 'fusion'), 0)
    t_out = next((int(c['t']) for c in swaps if c.get('hide') == 'fusion'), int(plan.get('frames', 0)))
    lead_f = next(f for f in plan['fighters'] if f['role'] == 'lead')
    fus_f = next(f for f in plan['fighters'] if f['role'] == 'fusion')

    def timed_segs(spec):
        t = 0
        out = []
        for raw in spec['segments']:
            d = _seg_dict(raw)
            dur = d.get('duration')
            if dur is None:
                dur = max(1, round(abs(float(d.get('end', 0)) - float(d.get('start', 0)))))
            dur = int(round(float(dur)))
            out.append((t, dur, d))
            t += dur
        return out

    spliced_segs = []
    for t0, dur, d in timed_segs(lead_f):
        if t0 >= t_in:
            continue
        if t0 + dur > t_in:
            spliced_segs.append(_trim_seg(d, t0, t_in, t0, dur))
        else:
            spliced_segs.append(d)
    first_fus = True
    for t0, dur, d in timed_segs(fus_f):
        t1 = t0 + dur
        a, b = max(t0, t_in), min(t1, t_out)
        if b <= a:
            continue
        seg = _trim_seg(d, a, b, t0, dur)
        if 'bank' not in seg or seg['bank'] in (None, 'own'):
            seg['bank'] = fusion_chara
        if first_fus:
            seg['blend'] = 0
            first_fus = False
        spliced_segs.append(seg)
    first_post = True
    for t0, dur, d in timed_segs(lead_f):
        t1 = t0 + dur
        if t1 <= t_out:
            continue
        seg = _trim_seg(d, max(t0, t_out), t1, t0, dur) if t0 < t_out else dict(d)
        if first_post:
            seg['blend'] = 0
            first_post = False
        spliced_segs.append(seg)
    lead_f['segments'] = spliced_segs

    lkeys = sorted(lead_f.get('root') or [], key=lambda k: k['t'])
    fkeys = sorted(fus_f.get('root') or [], key=lambda k: k['t'])
    f_at_in = None
    for k in fkeys:
        if k['t'] <= t_in:
            f_at_in = dict(k)
    if f_at_in is None:
        f_at_in = dict(fkeys[0]) if fkeys else {'t': t_in, 'pos': [0, 0, 0], 'yaw': 180}
    f_at_in['t'] = t_in
    f_at_in['cut'] = True
    mid_f = []
    for k in fkeys:
        if t_in < k['t'] <= t_out:
            kk = dict(k)
            if kk['t'] == t_out:
                kk.pop('cut', None)
            mid_f.append(kk)
    post_l = []
    for k in lkeys:
        if k['t'] >= t_out:
            kk = dict(k)
            if kk['t'] == t_out:
                kk['cut'] = True
            post_l.append(kk)
    lead_f['root'] = [dict(k) for k in lkeys if k['t'] < t_in] + [f_at_in] + mid_f + post_l
    plan['fighters'] = [f for f in plan['fighters'] if f['role'] != 'fusion']
    plan['camera'] = _rewrite_fusion(plan.get('camera', []))
    # the fusion's lines (spoken with its own voice while it stands in for the lead) count as its own fighter's
    plan['cues'] = _rewrite_fusion([dict(c, speaker='fusion') if c.get('cue') == 'voice' and c.get('role') == 'fusion'
                                    else c for c in plan.get('cues', [])])
    return plan, fusion_chara


def load(path):
    plan = json.loads(path.read_text(encoding='utf-8'))
    plan, fusion_chara = _splice_fusion(plan)
    name = plan.get('name', path.stem)
    warnings = []

    def warn(msg):
        warnings.append(f'{path.stem}: {msg}')

    if plan.get('fps', 30) != 30:
        raise PlanError(f'{name}: fps must be 30')
    hit_shares = 0.0
    legacy = {}
    roles = {}
    for f in plan['fighters']:
        role = f['role']
        if role not in ROLES or role in roles:
            raise PlanError(f'{name}: fighter role {role!r}')
        blend = int(f.get('blend', 4))
        segs, t = [], 0
        for raw in f['segments']:
            d = dict(zip(('anim', 'start', 'end', 'duration'), raw)) if isinstance(raw, list) else dict(raw)
            anim = d['anim']
            bank = d.get('bank', 'common' if role == 'victim' else 'own')
            start, end = d.get('start', 0), d.get('end', 'end')
            flags, source, src_hits = 0, SRC_BANK, []
            if isinstance(anim, str) and anim.startswith('aimdown:'):
                part = anim.split(':', 1)[1]
                if part not in AIMDOWN:
                    raise PlanError(f'{name}: {role}: unknown clip {anim!r}')
                anim = AIMDOWN[part]
                bank = 'own'
            elif isinstance(anim, str) and anim.startswith('model:'):
                sid = int(anim.split(':')[1])
                anim, source = sid - 385, SRC_MESH
            elif isinstance(anim, str) and anim.startswith('android:'):
                sid = int(anim.split(':')[1])
                if sid in ANDROID_MESH:
                    anim, bank, source = ANDROID_MESH[sid], 102, SRC_MESH
                elif 352 <= sid <= 361:
                    anim, bank = sid, 101
                else:
                    raise PlanError(f'{name}: {role}: unknown clip {anim!r}')
                src_hits = ANDROID_CONTACTS.get(sid, [])
                # an Android 17 or 18 fighter plays its own copy; anybody else the donor's, retargeted
            elif isinstance(anim, str) and anim.startswith('vbarrage:'):
                # Vegeta (second form) 36's throw clip with only the hit records inside the played window (the
                # barrage after the opening flip kick): bank 36, hits outside start..end are dropped at play time
                anim, bank = int(anim.split(':')[1]), 36
                flags |= 32
            elif isinstance(anim, str) and anim.startswith('special:'):
                sid = int(anim.split(':')[1])
                if sid not in SPECIAL_HOLD and sid not in SPECIAL_HELD:
                    raise PlanError(f'{name}: {role}: unknown clip {anim!r}')
                anim, bank, source = sid, 'own', SRC_HOLD
                if d.get('lock_root', True):
                    warn(f'{role}: special:{sid} carries the pair placement in bone 0; lock_root should be false')
            elif isinstance(anim, str) and anim.startswith('nelson:'):
                part = anim.split(':', 1)[1]
                if part == 'holder':
                    anim, bank, source = 1200, 'own', SRC_NELSON
                elif part == 'victim':
                    anim, bank, source = 1210, 'own', SRC_NELSON
                else:
                    raise PlanError(f'{name}: {role}: unknown clip {anim!r}')
            elif isinstance(bank, int):
                if not isinstance(anim, int):
                    raise PlanError(f'{name}: {role}: bank {bank} needs a clip id')
            if isinstance(anim, str):
                if anim not in SYMBOLIC:
                    raise PlanError(f'{name}: {role}: unknown animation {anim!r}')
                anim_id = SYMBOLIC[anim]
            else:
                anim_id = int(anim)
            s = frame_ref(start, 'start', name)
            e = frame_ref(end, 'end', name)
            dur = d.get('duration')
            if dur is None:
                if s[0] or e[0]:
                    raise PlanError(f'{name}: {role}: a segment with "end" or "hit" frames needs a duration')
                dur = max(1, round(abs(e[2] - s[2])))
            dur = int(round(float(dur)))
            if dur <= 0:
                raise PlanError(f'{name}: {role}: duration {dur}')
            ca = d.get('contact_at')
            contacts = [] if ca is None else [float(x) for x in (ca if isinstance(ca, list) else [ca])]
            if len(contacts) > 8:
                raise PlanError(f'{name}: {role}: more than eight contacts in one segment')
            prev = -1.0
            for c in contacts:
                if not 0 <= c <= dur or c <= prev:
                    raise PlanError(f'{name}: {role}: contact_at {contacts} must increase within 0..{dur}')
                prev = c
            if d.get('lock_root', True):
                flags |= 1
            fit = d.get('contact_fit')
            if fit:
                if not contacts:
                    raise PlanError(f'{name}: {role}: contact_fit without contact_at')
                if fit is not True and fit != 'victim':
                    warn(f'{role}: contact_fit on {fit!r} fitted to the victim')
                flags |= 2
            if d.get('flip') and not (flags & 0x10):
                flags |= 4
            if d.get('pose'):
                flags |= 8
            if d.get('stay_down'):   # the victim's last segment: handed back lying (the game's lying-down action)
                flags |= 64
            limbs = []
            for b_str, spec in (d.get('limbs') or {}).items():
                if not isinstance(spec, (list, tuple)) or len(spec) < 2:
                    continue
                v = [float(x) for x in spec[1]]
                n_v = math.sqrt(sum(x * x for x in v))
                if n_v > 1e-9:
                    v = [x / n_v for x in v]
                limbs.append((int(b_str), int(spec[0]), v))
            segs.append(dict(anim=anim_id, flags=flags, blend=int(d.get('blend', blend)), t0=t, duration=dur,
                             start=s, end=e, contacts=contacts, source=source, src_hits=src_hits[:4],
                             bank=-2 if bank == 'common' else -1 if bank == 'own' else int(bank), limbs=limbs))
            t += dur
        keys = []
        for k in (f.get('root') or [{'t': 0, 'pos': [0, 0, 0], 'yaw': 0}]):
            p = list(k.get('pos', [0, 0, 0]))
            floor = k.get('y') == 'floor' or (len(p) > 1 and p[1] == 'floor')
            if floor:
                p[1] = 0.0
            if 'arc' in k:
                warn(f'{role}: root key "arc" at t{k["t"]} ignored')
            keys.append(dict(t=int(k['t']), ease=EASES.get(k.get('ease', 'linear'), 0),
                             flags=(1 if k.get('cut') else 0) | (2 if floor else 0) | (4 if k.get('terrain') else 0),
                             pos=[float(x) for x in p], yaw=float(k.get('yaw', 0)), pitch=float(k.get('pitch', 0)),
                             roll=float(k.get('roll', 0))))
        keys.sort(key=lambda k: k['t'])
        roles[role] = dict(segs=segs, keys=keys, end=t)
    for r in ROLES:
        if r not in roles:
            raise PlanError(f'{name}: no {r}')
    frames = int(plan.get('frames') or max(r['end'] for r in roles.values()))
    cams = []
    for k in sorted(plan['camera'], key=lambda k: k['t']):
        cams.append(dict(t=int(k['t']), ease=EASES.get(k.get('ease', 'linear'), 0),
                         flags=(1 if k.get('cut') else 0) | (2 if k.get('closeup') else 0),
                         eye=point(k['eye'], warn, f'camera t{k["t"]}'), look=point(k['look'], warn, f'camera t{k["t"]}'),
                         roll=float(k.get('roll', 0)), fov=float(k.get('fov') or 40)))
    cues = []
    burst_share = 0.0
    source_cues = list(plan.get('cues', []))

    def shooter(t):
        """Who fires the small blast that lands at t: the attacker a travelling sphere arriving at t starts from,
        else the first beam's role, else the partner."""
        for s in source_cues:
            at = s.get('at')
            if s.get('cue') == 'sphere' and isinstance(at, list) and at and isinstance(at[0], list) and \
                    len(at[0]) == 2 and isinstance(at[0][1], dict) and int(at[-1][0]) == t and \
                    at[0][1].get('actor') in ('lead', 'partner'):
                return at[0][1]['actor']
        for s in source_cues:
            if s.get('cue') == 'beam':
                return s['role']
        return 'partner'

    RING_DIM, RING_GLOW, RING_START = 0.5, 2.6, 0.2
    expanded = []
    for c in source_cues:
        if c.get('cue') == 'burst' and c.get('small'):
            # A small burst (a ki blast landing): the shooter's hit carrying the share, and an impact pop on a
            # fighter's chest (or a soft glow anywhere else).
            t, big = int(c['t']), float(c.get('radius') or 4)
            n = max(3, int(c.get('frames') or 9))
            at = c.get('at', {'actor': 'victim', 'bone': 17})
            col = [int(x) for x in c.get('color', [255, 220, 140])]
            if float(c.get('share', 0)) > 0:
                expanded.append({'cue': 'hit', 't': t, 'by': shooter(t), 'on': 'victim', 'bone': 31,
                                 'share': c.get('share', 0), 'far': True})
            if isinstance(at, dict) and at.get('actor') and at.get('bone', 17) == 17 and not any(at.get('offset', [0, 0, 0])):
                expanded.append({'cue': 'burst', 't': t, 'at': at, 'radius': big, 'share': 0.0, 'small': True})
            else:
                expanded.append({'cue': 'sphere', 't0': t, 't1': min(t + n, frames), 'soft': True, 'glow': 2.4,
                                 'at': at, 'role': 'victim',
                                 'radius': [[t, 0.12 * big], [t + n / 3.0, 0.5 * big], [t + n, 0.0]],
                                 'color': col, 'core': [min(255, int(x * 0.5 + 128)) for x in col]})
            continue
        if c.get('cue') == 'shockwave':
            t0 = int(c['t'])
            t1 = min(t0 + max(1, int(c.get('frames', 10))), frames)
            if t0 < t1:
                rad = float(c.get('radius', 10.0))
                col = [int(v) for v in c.get('color', [255, 240, 160])]
                expanded.append({'cue': 'sphere', 't0': t0, 't1': t1, 'at': c['at'],
                                 'radius': [[t0, rad * 0.25], [t1, rad]],
                                 'color': col, 'core': col, 'glow': 1.0, 'soft': True, 'ring': True})
            continue
        expanded.append(c)
        if c.get('cue') == 'sphere':
            at = c.get('at')
            if isinstance(at, list) and len(at) == 2 and all(isinstance(k, list) and len(k) == 2 for k in at):
                specs = [k[1] for k in at]
                if all(isinstance(s, dict) and 'actor' in s for s in specs) and specs[0]['actor'] != specs[1]['actor']:
                    arr_t = int(round(at[1][0]))
                    expanded.append({'cue': 'shake', 't': min(arr_t, frames - 1), 'strength': 0.7, 'frames': 3})
                    rad = c.get('radius', 20)
                    max_r = max(float(v) for _, v in rad) if isinstance(rad, list) else float(rad)
                    if (specs[0]['actor'] in ('lead', 'partner') and not c.get('soft') and
                            int(at[0][0]) == int(c['t0']) and int(at[0][0]) < arr_t and max_r <= 3.0 and arr_t < frames):
                        popped = any(o.get('cue') == 'burst' and o.get('small') and int(o.get('t', -1)) == arr_t
                                     for o in source_cues)
                        dst = specs[1]
                        if not popped and dst.get('bone', 17) == 17 and not any(dst.get('offset', [0, 0, 0])):
                            expanded.append({'cue': 'burst', 't': arr_t, 'at': dst, 'radius': 4.9,
                                             'share': 0.0, 'small': True})
    for c in expanded:
        kind = c.get('cue', c.get('type'))
        if kind in IGNORED_CUES:
            warn(f'cue {kind}: {IGNORED_CUES[kind]}')
            continue
        if kind not in CUE:
            warn(f'unknown cue {kind!r} ignored')
            continue
        row = dict(type=CUE[kind], role=-1, role2=-1, bone=-1, t=0, t1=0, frames=0, charge=0, fire=0, stop=0,
                   share=0.0, strength=0.0, peak=0.0, radius=0.0, rgb=(255, 255, 255), flags=0, travel=6, id=0,
                   scale=[], at=(0, 0, 0, 0, 0, 0.0, 0.0, 0.0), path=[], core=(235, 250, 255), mode=0)
        if kind == 'look':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']),
                       at=point(c.get('at', {'actor': 'victim', 'bone': 47}), warn, 'look'))
        elif kind == 'sphere':
            rad = c.get('radius', 20)
            keys = [[float(a), float(b)] for a, b in sorted(rad)] if isinstance(rad, list) else [[float(c['t0']), float(rad)]]
            if len(keys) > 10:
                warn(f'sphere radius keys {len(keys)} cut to 10')
                keys = keys[:10]
            at = c.get('at')
            path = [[int(a), point(b, warn, 'sphere')] for a, b in at] if isinstance(at, list) and at and \
                isinstance(at[0], list) and len(at[0]) == 2 and not isinstance(at[0][0], list) and \
                isinstance(at[0][1], (dict, list)) else [[int(c['t0']), point(at, warn, 'sphere')]]
            # played as a beam effect of its maker (the role the sphere first hangs over) whose two ends sit in
            # the sphere's centre, from t0 to t1
            keyed = isinstance(at, list) and at and isinstance(at[0], list) and len(at[0]) == 2 and \
                isinstance(at[0][1], (dict, list))
            first = at[0][1] if keyed else at
            maker = c.get('role') or (first.get('actor') if isinstance(first, dict) else None) or 'lead'
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(maker), scale=keys, path=path,
                       charge=int(c['t0']), fire=int(c['t0']), stop=int(c['t1']),
                       rgb=tuple(int(x) for x in c.get('color', [170, 220, 255])),
                       core=tuple(int(x) for x in c.get('core', [235, 250, 255])),
                       strength=min(4.0, max(1.0, float(c.get('glow', 2.2)))),
                       flags=(1 if c.get('color') else 0) | (2 if c.get('soft') else 0) | (4 if c.get('ring') else 0))
        if kind == 'hit':
            row.update(t=int(c['t']), role=ROLES.index(c['by']), role2=ROLES.index(c.get('on', 'victim')),
                       bone=int(c.get('bone', 21)), share=float(c.get('share', 0)),
                       flags=(1 if c.get('heavy') else 0) | (2 if c.get('far') else 0) | (0 if c.get('spark', True) else 4))
            hit_shares += row['share']
        elif kind == 'sfx':
            if int(c['id']) not in SFX_IDS:
                warn(f'sfx {c["id"]} is not a reviewed sound; skipped')
                continue
            row.update(t=int(c['t']), id=int(c['id']), role=ROLES.index(c['role']) if 'role' in c else -1)
        elif kind == 'voice':
            line = c.get('line')
            if line is None and 'named' not in c:
                line = LEGACY_SHOUT if c.get('kind') == 'shout' else LEGACY_EXERT[legacy.get(c['role'], 0)]
                legacy[c['role']] = 1 - legacy.get(c['role'], 0)
            line = int(line or 0)
            named = [(DISCS[d], int(k), int(v)) for d, calls in sorted((c.get('named') or {}).items())
                     for k, v in sorted(calls.items(), key=lambda kv: int(kv[0]))]
            if line and not 40 <= line <= 99:
                raise PlanError(f'{name}: voice line {line} is not a character voice line (40..99)')
            if any(not 0 < k < 255 or not 83 <= v <= 92 for _, k, v in named):
                raise PlanError(f'{name}: invalid technique call in {c.get("named")!r}')
            if not line and not named:
                continue
            row.update(t=int(c['t']), role=ROLES.index(c['role']), flags=1 if c.get('kind') == 'shout' else 0,
                       id=line, voice=named, speaker=c.get('speaker'))
        elif kind == 'shake':
            row.update(t=int(c['t']), strength=float(c['strength']), frames=int(c['frames']))
        elif kind == 'hitstop':
            row.update(t=int(c['t']), frames=int(c['frames']))
        elif kind == 'flash':
            row.update(t=int(c['t']), frames=int(c['frames']), peak=float(c.get('peak', 0.8)),
                       rgb=tuple(int(x) for x in c.get('color', [255, 255, 255])),
                       flags=1 if c.get('silhouette') else 0)
        elif kind == 'aura':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']))
            if c.get('color'):
                row.update(rgb=tuple(int(x) for x in c['color']), flags=1)
        elif kind == 'vanish':
            row.update(t=int(c['t']), role=ROLES.index(c['role']), flags=1 if c.get('mode') == 'in' else 0)
        elif kind == 'beam':
            sc = c.get('scale', 1.0)
            if isinstance(sc, list) and sc and isinstance(sc[0], list):
                keys = [[float(a), float(b)] for a, b in sorted(sc)][:10]
            elif isinstance(sc, list):
                keys = [[float(c['fire']), float(sc[0])], [float(c['stop']), float(sc[1])]]
            else:
                keys = [[float(c['fire']), float(sc)]]
            aim = c.get('aim', c.get('to', {'actor': 'victim', 'bone': 17}))
            row.update(t=int(c['charge']), charge=int(c['charge']), fire=int(c['fire']), stop=int(c['stop']),
                       role=ROLES.index(c['role']), bone=int(c.get('from_bone', 31)), scale=keys,
                       travel=int(c.get('travel', 6)), flags=(1 if c.get('through') else 0) | (2 if c.get('color') else 0) |
                       (16 if c.get('end') == 'native' else 0) | (32 if c.get('look') == 'own' else 0),
                       rgb=tuple(int(x) for x in c.get('color', [255, 255, 255])), at=point(aim, warn, 'beam aim'),
                       radius=float(c.get('charge_size', 0)), mode=MUZZLES.get(c.get('muzzle', 'auto'), 0))
            if c.get('lent_at_fire'):
                # a fighter without a beam of his own fires a lent pack (another fighter's technique): it is started
                # on the fire tick, as a named pack is, and the plan's charge glow covers the charge (the lent pack's
                # own charge keeps its lender's colours: Goku's blue Kamehameha ball on Vegeta's hands): beam flag 8
                row['flags'] |= 8
            pk = c.get('pack')
            if pk:
                # a named technique's own effect pack (chara, technique slot), lent to the firing fighter: beam flag
                # 4, core = (chara, slot, 0)
                row['flags'] |= 4
                row['core'] = (int(pk['chara']), int(pk['slot']), 0)
            cb = c.get('charge_bones')
            if cb:
                # played as charge flashes in each listed hand: id = first | second << 8 (127 = between the palms)
                cb = cb if isinstance(cb, list) else [cb]
                ids = [127 if b == 'mid' else int(b) for b in cb][:2]
                if len(cb) > 2:
                    warn(f'beam {c["role"]}: charge_bones {cb}: only the first two are played')
                row['id'] = ids[0] | ((ids[1] if len(ids) > 1 else 0) << 8)
            if c['stop'] - c['fire'] > 590:
                raise PlanError(f'{name}: a beam longer than 590 frames')
        elif kind == 'burst':
            row.update(t=int(c['t']), share=float(c.get('share', 0)), radius=float(c.get('radius', 0)),
                       at=point(c.get('at', {'actor': 'victim', 'bone': 17}), warn, 'burst'),
                       flags=1 if c.get('small') else 0)
            burst_share += row['share']
        elif kind == 'face':
            if c.get('expr') not in FACES:
                warn(f'face {c.get("expr")!r} unknown; skipped')
                continue
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']), id=FACES[c['expr']])
        elif kind == 'trail':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']))
            if c.get('color'):   # (the native player draws a comet's streak in it: both attackers' trails alike)
                row.update(rgb=tuple(int(x) for x in c['color']), flags=1)
        elif kind == 'speedlines':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=0)
        elif kind == 'hold':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['by']), role2=ROLES.index(c['on']))
        elif kind == 'weapon':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']))
        elif kind == 'crash':
            # "dust": the size of the game's ground dust ring (1 = the fighter's own landing dust; the player keeps it
            # in the cue's strength): from a low close camera the full ring stands in front of the shot as a wall
            row.update(t=int(c['t']), role=ROLES.index(c['role']), frames=int(c.get('frames', 60)),
                       strength=float(c.get('dust', 0.0)))
        elif kind == 'nelson':
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c.get('holder', 'lead')),
                       role2=ROLES.index(c.get('victim', 'victim')))
        elif kind == 'attach':
            at_b = 127 if c.get('at') == 'hands' else int(c['at'])
            off = [float(x) for x in c.get('offset', [0.0, 0.0, 0.0])]
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']),
                       role2=ROLES.index(c['to']), bone=int(c['bone']), id=at_b,
                       charge=max(1, int(c.get('ease_in', 2))), frames=max(0, int(c.get('release', 8))),
                       at=(0, 0, 0, 0, 0, *off))
        elif kind == 'swap':
            row.update(t=int(c['t']), flags=1 if c.get('show') == 'fusion' else 0)
        elif kind == 'charge':
            # the game's ki charge from t0 (its charge effects and sounds), the effects growing from size grow[0] to
            # grow[1] (1 = their normal size), the full-charge burst at t1 (a second row, flag 1; "rays": light rays
            # from the body); "color": the fighter's effects in that colour until "tail" ticks after the burst;
            # "burst": the effects' size from the burst on, i.e. the burst's particles (default grow[1]); "ring": the
            # burst's shock wave, times the game's (0 none)
            g = c.get('grow', [1.0, 1.0])
            row.update(t=int(c['t0']), t1=int(c['t1']), role=ROLES.index(c['role']), strength=float(g[0]),
                       peak=float(g[1]), radius=float(c.get('burst', g[1])), frames=int(c.get('tail', 24)),
                       fire=int(round(100 * float(c.get('ring', 1.0)))),
                       rgb=tuple(int(x) for x in c.get('color', [255, 255, 255])),
                       flags=(2 if c.get('rays') else 0) | (4 if c.get('sound', True) else 0) |
                             (8 if c.get('color') else 0))
            if row['t1'] <= row['t']:
                raise PlanError(f'{name}: a charge must end after it starts')
            if not row['radius'] > 0 or not 0 <= row['fire'] <= 200:
                raise PlanError(f'{name}: a charge\'s "burst" must be above 0, its "ring" 0-2')
            cues.append(dict(row, t=row['t1'], flags=row['flags'] | 1))
        cues.append(row)
    cues.sort(key=lambda r: (r['t'], r['type']))
    cues = voice_rules(cues, warn)
    total = hit_shares + burst_share
    if total <= 0:
        raise PlanError(f'{name}: damage shares add up to nothing')
    if abs(total - 100) > 0.5:
        warn(f'damage shares add up to {total:g}, scaled to 100')
    # The staging's size: root keys of a fighter that is vanished at that time (parked off stage) do not count.
    radius = 0.0
    for role, r in roles.items():
        ri = ROLES.index(role)
        vanish = sorted((c['t'], c['flags'] & 1) for c in cues if c['type'] == CUE['vanish'] and c['role'] == ri)
        def hidden(t):
            state = bool(vanish) and vanish[0][1] == 1   # first cue "in": hidden from the start
            for vt, vin in vanish:
                if vt > t:
                    break
                state = not vin
            return state
        for k in r['keys']:
            if not hidden(k['t']):
                radius = max(radius, math.hypot(k['pos'][0], k['pos'][2]))
    stops = sum(c['frames'] for c in cues if c['type'] == CUE['hitstop'])
    return dict(name=name, title=str(plan.get('title') or name).replace('"', "'"), frames=frames, ground=float(plan.get('ground_y', 0)), roles=roles, cams=cams, cues=cues,
                share_total=total, radius=radius + 20.0, stops=stops, disc=plan.get('disc', 'bt3'),
                dashed=plan.get('dashed', 'lead'), sacrifice=bool((plan.get('options') or {}).get('sacrifice')),
                fusion_chara=fusion_chara), warnings


def c_point(p):
    return '{%d,{%d,%d,%d},%d,%sf,%sf,%sf}' % (p[0], p[1], p[2], p[3], p[4], fmt(p[5]), fmt(p[6]), fmt(p[7]))


def fmt(x):
    s = repr(float(x))
    return s if ('e' in s or '.' in s) else s + '.0'


def c_ident(name):
    return re.sub(r'\W', '_', name)


def emit(plans, registry):
    out = ['/* Generated by port/tools/tag_plan_compile.py from the plan files in port/data/tag_plans. Do not edit. */']
    for p in plans:
        n = c_ident(p['name'])
        for ri, role in enumerate(ROLES):
            r = p['roles'][role]
            rows = []
            for si, s in enumerate(r['segs']):
                c = s['contacts'] + [0.0] * (8 - len(s['contacts']))
                h = s['src_hits'] + [(0, 0)] * (4 - len(s['src_hits']))
                limb_sym = 'NULL'
                if s['limbs']:
                    limb_sym = '%s_limb%d_%d' % (n, ri, si)
                    out.append('static const TagPlanLimb %s[%d]={%s};' % (
                        limb_sym, len(s['limbs']), ','.join(
                            '{%d,%d,{%sf,%sf,%sf}}' % (b, ch, fmt(v[0]), fmt(v[1]), fmt(v[2]))
                            for b, ch, v in s['limbs'])))
                rows.append('{%d,%d,%d,%d,%d,%d,%d,{%d,%d,%sf},{%d,%d,%sf},%d,{%sf,%sf,%sf,%sf,%sf,%sf,%sf,%sf},%d,{%s},{%s},%s,%d}' % (
                    s['anim'], s['flags'], s['blend'], s['bank'], s['source'], s['t0'], s['duration'],
                    s['start'][0], s['start'][1], fmt(s['start'][2]), s['end'][0], s['end'][1], fmt(s['end'][2]),
                    len(s['contacts']), *map(fmt, c), len(s['src_hits']), ','.join(str(f) for f, _ in h),
                    ','.join('0x%X' % m for _, m in h), limb_sym, len(s['limbs'])))
            out.append('static const TagPlanSeg %s_seg%d[%d]={\n %s};' % (n, ri, len(rows), ',\n '.join(rows)))
            rows = ['{%d,%d,%d,{%sf,%sf,%sf},%sf,%sf,%sf}' % (k['t'], k['ease'], k['flags'], *map(fmt, k['pos']),
                    fmt(k['yaw']), fmt(k['pitch']), fmt(k['roll'])) for k in r['keys']]
            out.append('static const TagPlanKey %s_key%d[%d]={\n %s};' % (n, ri, len(rows), ',\n '.join(rows)))
        rows = ['{%d,%d,%d,%s,%s,%sf,%sf}' % (k['t'], k['ease'], k['flags'], c_point(k['eye']), c_point(k['look']),
                fmt(k['roll']), fmt(k['fov'])) for k in p['cams']]
        out.append('static const TagPlanCam %s_cam[%d]={\n %s};' % (n, len(rows), ',\n '.join(rows)))
        rows = []
        for ci, c in enumerate(p['cues']):
            sc = c['scale'] + [[0.0, 0.0]] * (10 - len(c['scale']))
            path = 'NULL'
            if c['path']:
                path = '%s_path%d' % (n, ci)
                out.append('static const TagPlanPathKey %s[%d]={%s};' % (path, len(c['path']), ','.join(
                    '{%d,%s}' % (t, c_point(q)) for t, q in c['path'])))
            voice = 'NULL'
            if c.get('voice'):
                voice = '%s_voice%d' % (n, ci)
                out.append('static const u8 %s[%d]={%s,0};' % (voice, 3 * len(c['voice']) + 1, ','.join(
                    '%d,%d,%d' % v for v in c['voice'])))
            rows.append('{%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%sf,%sf,%sf,%sf,{%d,%d,%d},%d,{%d,%d,%d},%d,%d,{%s},%s,%s,%d,%s}' % (
                c['type'], c['role'], c['role2'], c['bone'], c['t'], c['t1'], c['frames'], c['charge'], c['fire'],
                c['stop'], c['travel'], c['id'], fmt(c['share'] * 100.0 / p['share_total']), fmt(c['strength']),
                fmt(c['peak']), fmt(c['radius']), *c['rgb'], c['flags'], *c['core'], c['mode'], len(c['scale']),
                ','.join('{%sf,%sf}' % (fmt(a), fmt(b)) for a, b in sc), c_point(c['at']), path, len(c['path']), voice))
        out.append('static const TagPlanCue %s_cue[%d]={\n %s};' % (n, len(rows), ',\n '.join(rows)))
    out.append('const TagPlan tagPlans[TAG_PLAN_COUNT]={')
    for p in plans:
        n = c_ident(p['name'])
        acts = ','.join('{%s_seg%d,%d,%s_key%d,%d,%d}' % (n, i, len(p['roles'][r]['segs']), n, i,
                        len(p['roles'][r]['keys']), p['roles'][r]['end']) for i, r in enumerate(ROLES))
        out.append(' {"%s","%s",%d,%d,%sf,%sf,%d,%d,%d,{%s},%s_cam,%d,%s_cue,%d,%d},' % (
            p['name'], p['title'], p['frames'], p['stops'], fmt(p['ground']), fmt(p['radius']), 1 if p['disc'] == 'bt4' else 0,
            ROLES.index(p['dashed']), 1 if p['sacrifice'] else 0, acts, n, len(p['cams']), n, len(p['cues']), p['fusion_chara']))
    out.append('};')
    index = {p['name']: i for i, p in enumerate(plans)}
    gen = registry['general']
    out.append('const s8 tagPlanGeneral[4]={%s};' % ','.join(str(index[gen[k]]) for k in
               ('two_ki', 'two_melee', 'mixed_ki_lead', 'mixed_ki_partner')))
    pairs = registry.get('pairs', [])
    rows = []
    options = {None: 0, 'spirit_bomb': 1, 'second': 2}
    for pr in pairs:
        for k in ('lead', 'partner'):
            if pr[k] != 'any' and len(pr[k]) > 12:
                raise PlanError(f'registry {pr["name"]}: more than 12 {k} characters')
        a = (pr['lead'] + [-1] * 12)[:12]
        b = [-2] + [-1] * 11 if pr['partner'] == 'any' else (pr['partner'] + [-1] * 12)[:12]
        rows.append('{"%s",%d,{%s},{%s},%d,%d,%d,%d}' % (
            pr['name'], {'bt3': 1, 'bt4': 2, 'any': 3}[pr.get('disc', 'any')], ','.join(map(str, a)),
            ','.join(map(str, b)), index[pr['plans']['lead']], index[pr['plans'].get('partner', pr['plans']['lead'])],
            1 if pr.get('partner_dash') == 'lead_role' else 0, options[pr.get('option')]))
    out.append('const TagPlanPair tagPlanPairs[TAG_PLAN_PAIR_COUNT]={\n %s};' % ',\n '.join(rows or ['{0}']))
    return '\n'.join(out) + '\n', len(pairs)


def header_counts(plans, npairs):
    return ('/* Generated by port/tools/tag_plan_compile.py. Do not edit. */\n'
            '#define TAG_PLAN_COUNT %d\n#define TAG_PLAN_PAIR_COUNT %d\n' % (len(plans), max(1, npairs)) +
            ''.join('#define TAG_PLAN_%s %d\n' % (c_ident(p['name']).upper(), i) for i, p in enumerate(plans)))


def build():
    registry = json.loads((PLANS / 'registry.json').read_text(encoding='utf-8'))
    kept = []
    for pr in registry.get('pairs', []):
        missing = [n for n in pr['plans'].values() if not (PLANS / (n + '.json')).exists()]
        if missing and pr.get('optional'):
            print(f'warning: pair {pr["name"]} left out: no plan file {", ".join(missing)} yet')
            continue
        kept.append(pr)
    registry['pairs'] = kept
    names = []
    # test_only: compiled and playable by the test fixture (forced plan), never chosen for players
    for n in list(registry['general'].values()) + [x for pr in registry.get('pairs', []) for x in pr['plans'].values()] + \
            [n for n in registry.get('test_only', []) if (PLANS / (n + '.json')).exists()]:
        if n not in names:
            names.append(n)
    plans, warnings = [], []
    for n in names:
        p, w = load(PLANS / (n + '.json'))
        plans.append(p)
        warnings += w
    body, npairs = emit(plans, registry)
    return header_counts(plans, npairs), body, plans, warnings


def main():
    head, body, plans, warnings = build()
    text = head + body
    for w in warnings:
        print('warning:', w)
    if '--check' in sys.argv:
        ok = OUT.exists() and OUT.read_text(encoding='utf-8') == text
        print('tag plan tables', 'up to date' if ok else 'OUT OF DATE')
        sys.exit(0 if ok else 1)
    OUT.write_text(text, encoding='utf-8', newline='\n')
    for p in plans:
        print(f"{p['name']}: {p['frames']} frames + {p['stops']} hitstop, {sum(len(r['segs']) for r in p['roles'].values())} "
              f"segments, {len(p['cams'])} camera keys, {len(p['cues'])} cues, radius {p['radius']:.0f}")
    print('wrote', OUT.relative_to(ROOT).as_posix())


if __name__ == '__main__':
    main()
