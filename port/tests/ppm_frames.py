"""Pictures of a tag attack run: the PPM frames the game wrote (BT3_TAG_SHOTS) become PNG files, a contact sheet
(sheet.jpg, every fourth picture) and, when OpenCV is installed, a clip (clip.mp4, 10 pictures per second = the
scene at one third of its speed... every third scene frame, so real time at 10 fps). The PPM files are removed. Pictures numbered 9000 and up (HUD pictures before the scene) stay out of the sheet and the clip."""
import pathlib


def convert(folder, fps=10):
    from PIL import Image
    folder = pathlib.Path(folder)
    shots = sorted(folder.glob('*.ppm'))
    pngs = []
    for p in shots:
        im = Image.open(p).convert('RGB')
        hud = p.stem.isdigit() and int(p.stem) >= 9000
        png = p.with_suffix('.png' if hud or fps <= 10 else '.jpg')   # 30 per second: JPEG (disk space)
        im.save(png, **({} if png.suffix == '.png' else {'quality': 93}))
        pngs.append(png)
        p.unlink()
    if not pngs:
        pngs = sorted(list(folder.glob('[0-9]*.png')) + list(folder.glob('[0-9]*.jpg')))
    pngs = [p for p in pngs if not (p.stem.isdigit() and int(p.stem) >= 9000)]   # HUD pictures stay apart
    if not pngs:
        return 0
    picks = pngs[::max(1, round(4 * fps / 10))]   # a picture every 0.4 s
    first = Image.open(picks[0])
    w, h = first.size
    tw, th = 320, int(320 * h / w)
    cols = 6
    rows = (len(picks) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * tw, rows * th), (10, 10, 16))
    for i, png in enumerate(picks):
        sheet.paste(Image.open(png).resize((tw, th)), ((i % cols) * tw, (i // cols) * th))
    sheet.save(folder / 'sheet.jpg', quality=85)
    import shutil, subprocess
    if shutil.which('ffmpeg'):   # H.264 from the numbered pictures, at the rate they were taken (real time)
        listing = folder / 'clip-frames.txt'
        listing.write_text(''.join("file '%s'\nduration %f\n" % (p.name, 1.0 / fps) for p in pngs))
        r = subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', str(listing),
                            '-vf', 'fps=%d,scale=trunc(iw/2)*2:trunc(ih/2)*2,format=yuv420p' % fps,   # (H.264 needs even sizes: the window is 1279 wide) '-c:v', 'libx264', '-crf', '18', '-preset', 'medium',
                            str(folder / 'clip.mp4')], capture_output=True)
        listing.unlink()
        if r.returncode == 0:
            return len(pngs)
    try:
        import cv2
        out = cv2.VideoWriter(str(folder / 'clip.mp4'), cv2.VideoWriter_fourcc(*'mp4v'), fps, (w, h))
        for png in pngs:
            out.write(cv2.imread(str(png)))
        out.release()
    except Exception:
        pass
    return len(pngs)
