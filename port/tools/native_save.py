"""Copy a selected native/PCSX2 save; never alter the source card."""
from pathlib import Path
import re
from mc_extract import Card

CANONICAL = 'BASLUS-21678DBZT3'
SAVE_NAMES = re.compile(r'^(?:BASLUS-21678DBZT3|BESLES-54945DBZT3|BISLPS-25815DBZSM)$', re.I)
# The save a BT4 disc makes on PCSX2. Its layout is not the native BT4 save (the native game keeps the extra BT4
# equipment in native-bt4-custom.bin), so setup names it instead of importing it.
BT4_PCSX2_SAVE = re.compile(r'^BASLUS-21978DBZT4$', re.I)
CARD_MAGIC = b'Sony PS2 Memory Card Format '
# The disc setup installs -> the save folder that disc's game writes on a PS2 card (preferred when a card has several).
PROFILE_SAVES = {'bt3-us': 'BASLUS-21678DBZT3', 'bt3-eu': 'BESLES-54945DBZT3', 'bt3-jp': 'BISLPS-25815DBZSM',
                 'bt4-en': 'BASLUS-21678DBZT3', 'bt4-es': 'BASLUS-21678DBZT3'}

NO_SAVE = ('This memory card has no BT3 save (BASLUS-21678DBZT3, BESLES-54945DBZT3 or BISLPS-25815DBZSM). '
           'Leave the save empty to start a new one. / Esta tarjeta de memoria no tiene partida de BT3; deja la '
           'partida vacía para empezar una nueva.')
BT4_ONLY = ('This memory card only has a BT4 save made on PCSX2 (BASLUS-21978DBZT4). The native version cannot import '
            'BT4 saves from PCSX2 yet: leave the save empty to start a new one. / Esta tarjeta solo tiene una partida '
            'de BT4 hecha en PCSX2, que la versión nativa aún no puede importar: deja la partida vacía para empezar '
            'una nueva.')
SEVERAL = ('This memory card has several BT3 saves ({names}) and none of them belongs to the chosen disc. Choose the '
           'save folder itself (PCSX2 folder card or an exported save). / Esta tarjeta tiene varias partidas de BT3 '
           '({names}) y ninguna es del disco elegido: elige la carpeta de la partida.')


def is_card_file(path):
    """A PS2 memory card image whatever its extension (.ps2, .mcd, .mc2, .bin ...): the card header decides."""
    try:
        with open(path, 'rb') as stream:
            return stream.read(len(CARD_MAGIC)) == CARD_MAGIC
    except OSError:
        return False


def card_save(card, profile=None):
    """(folder, entries) of the one BT3 save to take from a card; ValueError with the reason otherwise."""
    entries = list(card.walk())
    candidates = [(n, size, first) for n, size, first in entries
                  if SAVE_NAMES.fullmatch(Path(n).name) and Path(n).parent.name.casefold() == Path(n).name.casefold()
                  and size == 16384]
    if len(candidates) > 1 and profile in PROFILE_SAVES:
        wanted = PROFILE_SAVES[profile].casefold()
        candidates = [c for c in candidates if Path(c[0]).name.casefold() == wanted] or candidates
    if len(candidates) == 1:
        return candidates[0], entries
    if candidates:
        raise ValueError(SEVERAL.format(names=', '.join(sorted(Path(n).name for n, _, _ in candidates))))
    if any(BT4_PCSX2_SAVE.fullmatch(Path(n).name) for n, _, _ in entries):
        raise ValueError(BT4_ONLY)
    raise ValueError(NO_SAVE)


def collect(source, profile=None):
    """The save files to install from `source`: a PS2 memory card image (any extension), a save folder (also a PCSX2
    folder memory card or a native/Recomp saves folder) or the 16 KB save file. `profile` (the disc's native_tables
    id) picks that disc's save when a card holds several."""
    source = Path(source)
    if source.is_file() and (source.suffix.lower() == '.ps2' or is_card_file(source)):
        card = Card(source)
        (name, size, first), entries = card_save(card, profile)
        folder = str(Path(name).parent).replace('\\', '/')
        files = {Path(n).name: card.read(c, length) for n, length, c in entries
                 if str(Path(n).parent).replace('\\', '/') == folder and Path(n).name in (Path(name).name, 'icon.sys', 'dbzsm.ico')}
        files[CANONICAL] = files.pop(Path(name).name)
        return files, None
    if source.is_file():
        candidates = [source] if SAVE_NAMES.fullmatch(source.name) else []
        root = source.parent
    elif source.is_dir():
        # Only standard card/save locations, not an unbounded recursive scan.
        candidates = []
        bt4 = False
        for directory in [source, source / 'card1', source / 'saves', source / 'saves/card1']:
            if not directory.is_dir():
                continue
            for child in directory.iterdir():
                if child.is_file() and SAVE_NAMES.fullmatch(child.name):
                    candidates.append(child)
                elif child.is_dir() and SAVE_NAMES.fullmatch(child.name) and (child / child.name).is_file():
                    candidates.append(child / child.name)
                elif BT4_PCSX2_SAVE.fullmatch(child.name):
                    bt4 = True
        candidates = list({p.resolve(): p for p in candidates}.values())
        if len(candidates) > 1 and profile in PROFILE_SAVES:
            wanted = PROFILE_SAVES[profile].casefold()
            candidates = [p for p in candidates if p.name.casefold() == wanted] or candidates
        if not candidates and bt4:
            raise ValueError(BT4_ONLY)
        root = source
    else:
        raise ValueError('The selected save location does not exist.')
    if len(candidates) != 1 or candidates[0].stat().st_size != 16384:
        raise ValueError('Choose a BT3/BT4 save folder, its 16 KB save file, or a PCSX2 .ps2 memory card.')
    save = candidates[0]
    files = {CANONICAL: save.read_bytes()}
    for name, limit in [('icon.sys', 4096), ('dbzsm.ico', 1024 * 1024)]:
        path = save.parent / name
        if path.is_file() and path.stat().st_size <= limit:
            files[name] = path.read_bytes()
    custom = None
    for parent in [root, save.parent.parent, save.parent.parent.parent]:
        path = parent / 'native-bt4-custom.bin'
        if path.is_file() and path.stat().st_size == 8 + 153 * 56:
            data = path.read_bytes()
            if data[:8] == b'BT4CUST1':
                custom = data
                break
    return files, custom


def write(collected, target):
    files, custom = collected
    target = Path(target)
    folder = target / 'card1' / CANONICAL
    folder.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        (folder / name).write_bytes(data)
    if custom is not None:
        (target / 'native-bt4-custom.bin').write_bytes(custom)
