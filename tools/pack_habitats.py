#!/usr/bin/env python3
"""The painted pictures (habitats and spooky sceneries) as one SD pack.

    python tools/pack_habitats.py --from <TamaAnimal>/build

They were painted for Tamanimals (the owner's own project, same engine; see
tools/gen/habitats.py and hd_scenes.py there). They hold no creatures. This copies
habNN.bin and scnNN.bin to build/habitats/ and writes web/sprites-habitats.pak,
which the installer sends to /mons/ on the card.
"""
import argparse
import glob
import os
import shutil

from pack_bundle import write_pak

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'build', 'habitats')
PAK = os.path.join(HERE, '..', 'web', 'sprites-habitats.pak')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--from', dest='src', required=True, help='the build folder of Tamanimals')
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    found = (glob.glob(os.path.join(a.src, 'habitats', 'hab[0-9][0-9].bin'))
             + glob.glob(os.path.join(a.src, 'scenes', 'scn[0-9][0-9].bin')))
    if len(found) != 46:
        raise SystemExit('expected 36 habitats and 10 sceneries, found %d files' % len(found))
    files = sorted(shutil.copy(f, OUT) for f in found)
    write_pak(PAK, files)
    print('%d pictures, %d bytes' % (len(files), os.path.getsize(PAK)))


if __name__ == '__main__':
    main()
