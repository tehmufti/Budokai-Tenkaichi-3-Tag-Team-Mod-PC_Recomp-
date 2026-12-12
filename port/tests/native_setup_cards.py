"""Setup's save import from the memory cards players have: .ps2 and renamed card images, PCSX2 folder cards, cards
with several saves or only a BT4 (PCSX2) save, and damaged images that must not show a raw struct error."""
from pathlib import Path
import struct, sys, tempfile, unittest
from unittest.mock import patch
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'port/tools'))
import native_setup as setup
import native_save as saves

SAVE = bytes(range(256)) * 64


class FakeCard:
    """mc_extract.Card's walk()/read() over a {path: bytes} dict."""
    def __init__(self, files):
        self.files = files
        self.order = list(files)

    def __call__(self, path):
        return self

    def walk(self):
        for i, name in enumerate(self.order):
            yield name, len(self.files[name]), i

    def read(self, first, length):
        return self.files[self.order[first]][:length]


def card(**saves_by_folder):
    files = {}
    for folder, data in saves_by_folder.items():
        files[f'{folder}/icon.sys'] = b'icon'
        files[f'{folder}/{folder}'] = data
    return FakeCard(files)


class CardImportTests(unittest.TestCase):
    def collect(self, fake, name='Mcd001.ps2', profile=None, header=saves.CARD_MAGIC):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d)/name
            path.write_bytes(header + bytes(64))
            with patch.object(saves, 'Card', fake):
                return saves.collect(path, profile)

    def test_a_usa_card_is_imported_as_the_native_save(self):
        files, custom = self.collect(card(**{'BASLUS-21678DBZT3': SAVE}))
        self.assertEqual(files[saves.CANONICAL], SAVE)
        self.assertEqual(files['icon.sys'], b'icon')
        self.assertIsNone(custom)

    def test_renamed_card_images_are_recognised_by_their_header(self):
        for name in ('Mcd001.mcd', 'card.bin', 'Card.MC2', 'memory card'):
            with self.subTest(name=name):
                files, _ = self.collect(card(**{'BASLUS-21678DBZT3': SAVE}), name)
                self.assertEqual(files[saves.CANONICAL], SAVE)
        with self.assertRaises(ValueError):    # not a card and not a save file
            self.collect(card(**{'BASLUS-21678DBZT3': SAVE}), 'notes.bin', header=b'hello')

    def test_a_card_with_only_a_bt4_pcsx2_save_says_so(self):
        with self.assertRaises(ValueError) as caught:
            self.collect(card(**{'BASLUS-21978DBZT4': SAVE}))
        self.assertIn('BASLUS-21978DBZT4', str(caught.exception))
        self.assertIn('/', str(caught.exception))  # English / Spanish

    def test_a_card_without_any_save_says_so(self):
        with self.assertRaises(ValueError) as caught:
            self.collect(card(**{'BASLUS-21304': b'other game'}))
        self.assertIn('no BT3 save', str(caught.exception))

    def test_several_saves_take_the_one_of_the_chosen_disc(self):
        europe = bytes(reversed(SAVE))
        both = card(**{'BASLUS-21678DBZT3': SAVE, 'BESLES-54945DBZT3': europe})
        self.assertEqual(self.collect(both, profile='bt3-eu')[0][saves.CANONICAL], europe)
        self.assertEqual(self.collect(both, profile='bt3-us')[0][saves.CANONICAL], SAVE)
        with self.assertRaises(ValueError) as caught:
            self.collect(both, profile=None)
        self.assertIn('BESLES-54945DBZT3', str(caught.exception))

    def test_a_pcsx2_folder_card_is_a_save_folder(self):
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)/'Mcd001.ps2'
            (folder/saves.CANONICAL).mkdir(parents=True)
            (folder/'_pcsx2_superblock').write_bytes(b'superblock')
            (folder/saves.CANONICAL/saves.CANONICAL).write_bytes(SAVE)
            files, _ = saves.collect(folder)
            self.assertEqual(files[saves.CANONICAL], SAVE)
            only_bt4 = Path(d)/'Mcd002.ps2'
            (only_bt4/'BASLUS-21978DBZT4').mkdir(parents=True)
            (only_bt4/'BASLUS-21978DBZT4'/'BASLUS-21978DBZT4').write_bytes(SAVE)
            with self.assertRaises(ValueError) as caught:
                saves.collect(only_bt4)
            self.assertIn('BT4', str(caught.exception))


class DamagedInputTests(unittest.TestCase):
    def test_a_raw_struct_error_becomes_a_readable_message(self):
        with tempfile.TemporaryDirectory() as d:
            iso = Path(d)/'game.iso'
            iso.write_bytes(b'')
            error = struct.error('unpack_from requires a buffer of at least 16 bytes for unpacking 16 bytes at '
                                 'offset 0 (actual buffer size is 0)')
            with patch.object(setup.native_tables, 'identify', side_effect=error):
                with self.assertRaises(ValueError) as caught:
                    setup.install(iso, Path(d)/'game', progress=lambda _: None)
            self.assertNotIn('unpack_from', str(caught.exception))
            self.assertIn('incomplete or damaged', str(caught.exception))

    def test_a_truncated_disc_image_is_explained_not_a_struct_error(self):
        # The reported message came from pycdlib reading a UDF anchor past the end of a truncated .iso; native_disc
        # turns that into a readable error (since Beta .5). An image of only zeros is rejected the same way.
        try:
            from native_disc import GameDisc
        except ImportError:
            self.skipTest('pycdlib is not installed')
        with tempfile.TemporaryDirectory() as d:
            iso = Path(d)/'zeros.iso'
            iso.write_bytes(bytes(40 * 2048))
            disc = GameDisc()
            with self.assertRaises(Exception) as caught:
                disc.open(iso)
            self.assertNotIsInstance(caught.exception, struct.error)


if __name__ == '__main__':
    unittest.main()
