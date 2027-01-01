"""Lists every recording the game could use and does not have yet.

Reads   Content/Data/voice-lines.csv   everything that is said, radio first and then the crew
        Content/Data/sounds.csv        every sound effect
Writes  Recordings/missing-voice-lines.csv and Recordings/missing-sounds.csv, with the same columns,
so each can go straight into its ComfyUI workflow. Run it after adding lines or copying recordings in:

    python Tools/recordings.py
"""
import csv, io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA, OUT = os.path.join(ROOT, 'Content', 'Data'), os.path.join(ROOT, 'Recordings')
MIXED_IN = {'war_radio_static', 'war_radio_key_on', 'war_radio_key_off'}  # used inside the radio workflow, never by the game


def takes(folder):
    """Names of the recordings in a folder, without the take number: click_00002_.mp3 is click."""
    found = set()
    for _, _, files in os.walk(os.path.join(ROOT, 'Content', folder)):
        for f in files:
            base, ext = os.path.splitext(f)
            if ext.lower() in ('.mp3', '.wav'):
                found.add(re.sub(r'(_\d{5,})?_*$', '', os.path.splitext(base)[0] if base.lower().endswith('.mp3') else base).lower())
    return found


def missing(sheet, folder, out):
    with open(os.path.join(DATA, sheet), encoding='utf-8-sig', newline='') as f:
        reader = csv.DictReader(f)
        rows, cols = list(reader), reader.fieldnames
    ids = [r['Id'] for r in rows]
    if len(ids) != len(set(ids)):
        sys.exit(f'{sheet}: the same Id appears twice')
    have = takes(folder)
    left = [r for r in rows if r['Id'].lower() not in have and r['Id'] not in MIXED_IN]
    text = io.StringIO()
    w = csv.DictWriter(text, cols, lineterminator='\r\n')
    w.writeheader()
    w.writerows(left)
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, out), 'w', encoding='utf-8', newline='') as f:
        f.write(text.getvalue())
    return rows, left


if __name__ == '__main__':
    rows, left = missing('voice-lines.csv', 'Voice', 'missing-voice-lines.csv')
    radio = sum('radio' in r['Sound'] for r in left)
    print(f'voice lines: {len(left)} of {len(rows)} missing. Rows 1-{radio} are radio, rows {radio + 1}-{len(left)} are crew voices')
    rows, left = missing('sounds.csv', 'SFX', 'missing-sounds.csv')
    print(f'sounds: {len(left)} of {len(rows)} missing: ' + ', '.join(r['Id'] for r in left))
