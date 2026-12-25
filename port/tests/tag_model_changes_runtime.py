"""Reload the stage and all ten forms on rematch. Test follow-ups after Body Change."""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path("port/build/bt3.exe"))
    parser.add_argument("--data", type=Path, default=Path("gamedata"))
    args = parser.parse_args()
    out = ROOT / "port/build/tag-model-changes" / args.data.name
    out.mkdir(parents=True, exist_ok=True)
    settings = out / "settings.txt"
    settings.write_text("tag_extra_intros=0\n")
    for case in range(34, 47):
        stress = case == 46
        actor = 2 if case % 2 else 0
        cast = ",".join(f"{i}:3" for i in range(10)) if stress else f"{actor}:86"
        name = "ten-forms" if stress else f"body-{actor}-{(case-34)//2}"
        env = {k:v for k,v in os.environ.items() if not k.startswith("BT3_")}
        env.update(BT3_GS="none", BT3_DEMO="1", BT3_UNCAPPED="1", BT3_TAG_TEAM="1",
                   BT3_TAG_PLAY="4", BT3_TAG_ROSTER="5,5" if stress else "2,2",
                   BT3_SETTINGS=str(settings), BT3_SAVES=str(out/"saves"),
                   BT3_TEST_STAGE="0", BT3_NOSOUND="1", BT3_UPDATE_CHECK="0",
                   SDL_AUDIO_DRIVER="dummy", BT3_DATA=str(ROOT / args.data),
                   BT3_TEST_FRAMES="4200", BT3_TAG_TEST_CINEMA=str(case),
                   BT3_TAG_TEST_CAST=cast)
        log = out / f"{name}.log"
        with log.open("wb") as f:
            result = subprocess.run([str(ROOT / args.exe)], cwd=ROOT, env=env,
                                    stdout=f, stderr=subprocess.STDOUT, timeout=120)
        assert result.returncode == 0 and "PASS check=99" in log.read_text(errors="replace"), log
        print("PASS", name, flush=True)


if __name__ == "__main__":
    main()
