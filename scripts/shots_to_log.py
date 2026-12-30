#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Proprietary and confidential. Use, copying or distribution requires
# written permission. See the LICENSE file.
"""Print the UI screenshots into the job log as base64 JPEG blocks.

Tooling only (docs/TESTING.md section 4): reviewers whose network cannot
reach the artifact storage host can still read the job log. Each image is
downscaled and written between ORBSHOT-BEGIN/ORBSHOT-END marker lines.
"""
import base64
import io
import sys
from pathlib import Path


def main(argv):
    root = Path(argv[1] if len(argv) > 1 else 'ui-shots')
    width = int(argv[2]) if len(argv) > 2 else 1280
    try:
        from PIL import Image  # pylint: disable=import-outside-toplevel
    except ImportError:
        print('shots_to_log: Pillow missing, nothing printed')
        return 0
    for png in sorted(root.rglob('*.png')):
        try:
            img = Image.open(png).convert('RGB')
            if img.width > width:
                img = img.resize((width, round(img.height * width / img.width)))
            buf = io.BytesIO()
            img.save(buf, 'JPEG', quality=72)
            data = base64.b64encode(buf.getvalue()).decode('ascii')
        except Exception as err:  # pylint: disable=broad-except
            print('shots_to_log: {}: {}'.format(png, err))
            continue
        rel = png.relative_to(root).as_posix()
        print('ORBSHOT-BEGIN ' + rel)
        for i in range(0, len(data), 4000):
            print(data[i:i + 4000])
        print('ORBSHOT-END ' + rel)
    for name in ('summary.md', 'results.json'):
        p = root / name
        if p.is_file():
            print('ORBSHOT-TEXT ' + name)
            print(p.read_text(encoding='utf-8', errors='replace'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
