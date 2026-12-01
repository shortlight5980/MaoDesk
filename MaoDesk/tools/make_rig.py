"""Regenerate the normalized, editable compact keyboard and registration points."""
import json
from pathlib import Path

W, H = 384, 320
ROOT = Path(__file__).resolve().parents[1]


def point(x, y):
    return [round(x / W, 7), round(y / H, 7)]


def plane(u, v):
    return point(110 - 10 * v + (197 + 22 * v) * u,
                 250 + 10 * u + (47 + 1.5 * u) * v)


rows = [
    "01:Esc 3b:F1 3c:F2 3d:F3 3e:F4 3f:F5 40:F6 41:F7 42:F8 43:F9 44:F10 57:F11 58:F12 152:Ins 153:Del",
    "29:` 02:1 03:2 04:3 05:4 06:5 07:6 08:7 09:8 0a:9 0b:0 0c:- 0d:= 0e:Back:2",
    "0f:Tab:1.5 10:Q 11:W 12:E 13:R 14:T 15:Y 16:U 17:I 18:O 19:P 1a:[ 1b:] 2b:\\:1.5",
    "3a:Caps:1.75 1e:A 1f:S 20:D 21:F 22:G 23:H 24:J 25:K 26:L 27:; 28:' 1c:Enter:2.25",
    "2a:Shift:2.25 2c:Z 2d:X 2e:C 2f:V 30:B 31:N 32:M 33:, 34:. 35:/ 36:Shift:1.75 148:Up 149:PgUp",
    "1d:Ctrl:1.25 15b:Win 38:Alt:1.25 39:Space:5.25 138:Alt:1.25 11d:Ctrl 14b:Left 150:Down 14d:Right 151:PgDn",
]
keys = []
for row, entries in enumerate(rows):
    segments = [item.split(":") for item in entries.split()]
    widths = [float(s[2]) if len(s) == 3 else 1.0 for s in segments]
    total, used = sum(widths), 0
    for (scan, label, *_), width in zip(segments, widths):
        left, right = 1 - (used + width) / total, 1 - used / total
        upper, lower = (5 - row) / 6, (6 - row) / 6
        keys.append(dict(scan=int(scan, 16), name=label, rightPaw=(left+right)/2 >= .5,
                         center=plane((left + right) / 2, (upper + lower) / 2),
                         face=[plane(left+.0028, upper+.016), plane(right-.0028, upper+.016),
                               plane(right-.0028, lower-.017), plane(left+.0028, lower-.017)],
                         accent=label in ("Esc", "Enter")))
        used += width
rig = dict(canvas=[W, H], seat=point(188, 246), head=point(189.7, 67.2),
           shoulders=[point(161.5, 147), point(211, 148)],
           resting=[point(169.8, 249.7), point(205, 250.2)],
           tucked=[point(164, 212), point(204, 214)],
           forehead=[point(154, 34), point(218, 65)],
           mouse=point(49, 262), keys=keys)
(ROOT / "rig_anchors.json").write_text(json.dumps(rig, indent=1) + "\n", encoding="utf-8")
