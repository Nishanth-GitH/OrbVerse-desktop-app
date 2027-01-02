#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Proprietary and confidential. Use, copying or distribution requires
# written permission. See the LICENSE file.
"""Print the UI screenshots into the job log as base64 JPEG blocks.

Tooling only (docs/TESTING.md section 4): reviewers whose network cannot
reach the artifact storage host can still read the job log. Each image is
downscaled and written between ORBSHOT-BEGIN/ORBSHOT-END marker lines.
After the images: summary.md (with the Chromium leftovers and styling
flags), leftovers.json and results.json, each after an ORBSHOT-TEXT line,
and one ORBSHOT-TEXT leftover line per leftover hit (easy to grep).

Robust to how the job log is stored and downloaded: the base64 is plain
ASCII in fixed-width lines of LINE_WIDTH characters, and an
'ORBSHOT-INFO <name> bytes=<n> b64=<m> sha256=<hex>' line before each
image lets a decoder check it. GitHub's raw log download puts a byte order
mark (U+FEFF) at the start of each stored log block and a timestamp before
every line; `--decode` strips both (and any other character that is not
base64) and checks the length and SHA-256 of each image:

  scripts/shots_to_log.py --decode job.log OUTDIR
"""
import base64
import binascii
import hashlib
import io
import json
import re
import sys
from pathlib import Path

LINE_WIDTH = 1000
# Optional GitHub timestamp ('2027-01-02T03:31:45.5299503Z ') at the start
# of a log line, after an optional byte order mark.
_TIMESTAMP = re.compile(r'^\ufeff?\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d+)?Z ?')
_NOT_BASE64 = re.compile(r'[^A-Za-z0-9+/=]')
_INFO = re.compile(r'^ORBSHOT-INFO (\S+) bytes=(\d+) b64=(\d+) sha256=([0-9a-f]{64})$')


def image_lines(rel, jpeg):
    """The log lines of one JPEG: INFO, BEGIN, fixed-width base64, END."""
    data = base64.b64encode(jpeg).decode('ascii')
    lines = ['ORBSHOT-INFO {} bytes={} b64={} sha256={}'.format(
        rel, len(jpeg), len(data), hashlib.sha256(jpeg).hexdigest()),
             'ORBSHOT-BEGIN ' + rel]
    lines += [data[i:i + LINE_WIDTH] for i in range(0, len(data), LINE_WIDTH)]
    lines.append('ORBSHOT-END ' + rel)
    return lines


def clean_line(line):
    """A log line without its timestamp, byte order mark, zero-width
    characters and line end."""
    line = _TIMESTAMP.sub('', line.rstrip('\r\n'))
    return line.lstrip('\ufeff\u200b\u200c\u200d\u2060')


def decode_log(text):
    """Images of a job log: [(name, jpeg bytes or None, problem or '')]."""
    out, info, name, chunks = [], {}, None, []
    for raw in text.splitlines():
        line = clean_line(raw)
        m = _INFO.match(line)
        if m:
            info[m.group(1)] = (int(m.group(2)), int(m.group(3)), m.group(4))
        elif line.startswith('ORBSHOT-BEGIN '):
            name, chunks = line[len('ORBSHOT-BEGIN '):].strip(), []
        elif line.startswith('ORBSHOT-END ') and name is not None:
            data = ''.join(chunks)
            try:
                jpeg, problem = base64.b64decode(data, validate=True), ''
            except (binascii.Error, ValueError) as err:
                jpeg, problem = None, 'bad base64 ({})'.format(err)
            want = info.get(name)
            if jpeg is not None and want:
                if len(data) != want[1] or len(jpeg) != want[0]:
                    problem = 'length {} / {}, expected {} / {}'.format(
                        len(jpeg), len(data), want[0], want[1])
                elif hashlib.sha256(jpeg).hexdigest() != want[2]:
                    problem = 'sha256 mismatch'
                if problem:
                    jpeg = None
            out.append((name, jpeg, problem))
            name = None
        elif name is not None:
            chunks.append(_NOT_BASE64.sub('', line))
    return out


def decode_main(log, outdir):
    outdir = Path(outdir)
    bad = 0
    for name, jpeg, problem in decode_log(
            Path(log).read_text(encoding='utf-8', errors='replace')):
        if jpeg is None:
            bad += 1
            print('shots_to_log: {}: {}'.format(name, problem))
            continue
        dest = outdir / (name[:-4] + '.jpg' if name.endswith('.png') else name)
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(jpeg)
    return 1 if bad else 0


def main(argv):
    if len(argv) > 1 and argv[1] == '--decode':
        return decode_main(argv[2], argv[3] if len(argv) > 3 else 'ui-shots-decoded')
    root = Path(argv[1] if len(argv) > 1 else 'ui-shots')
    width = int(argv[2]) if len(argv) > 2 else 1280
    try:
        from PIL import Image  # pylint: disable=import-outside-toplevel
    except ImportError:
        Image = None
        print('shots_to_log: Pillow missing, pictures not printed')
    for png in (sorted(root.rglob('*.png')) if Image is not None else []):
        try:
            img = Image.open(png).convert('RGB')
            if img.width > width:
                img = img.resize((width, round(img.height * width / img.width)))
            buf = io.BytesIO()
            img.save(buf, 'JPEG', quality=72)
        except Exception as err:  # pylint: disable=broad-except
            print('shots_to_log: {}: {}'.format(png, err))
            continue
        for line in image_lines(png.relative_to(root).as_posix(), buf.getvalue()):
            print(line)
    for name in ('summary.md', 'leftovers.json', 'results.json'):
        p = root / name
        if p.is_file():
            print('ORBSHOT-TEXT ' + name)
            print(p.read_text(encoding='utf-8', errors='replace'))
    for line in leftover_lines(root / 'leftovers.json'):
        print(line)
    return 0


def leftover_lines(path):
    """'ORBSHOT-TEXT leftover <page> <where> "<term>" x<count> [themes]: example'
    for each hit of leftovers.json (none if the file is missing or bad)."""
    try:
        data = json.loads(Path(path).read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return []
    lines = []
    for h in data.get('leftovers', []):
        lines.append('ORBSHOT-TEXT leftover {} {} "{}" x{} [{}]: {}'.format(
            h.get('name'), h.get('source'), h.get('term'), h.get('count'),
            ','.join(h.get('themes', [])), (h.get('examples') or [''])[0]))
    for s in data.get('styling', []):
        lines.append('ORBSHOT-TEXT styling {} [{}]: {}'.format(
            s.get('name'), s.get('theme'), '; '.join(s.get('flags', []))))
    return lines


if __name__ == '__main__':
    sys.exit(main(sys.argv))
