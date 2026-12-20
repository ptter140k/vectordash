Vector Dash level format v1
==========================

Files use UTF-8 text with one semicolon-separated record per line. Blank lines
and lines beginning with # are ignored. Spaces are trimmed from each field.

Exactly one level record is required:
  level;id;title;subtitle;bpm;length;scrollSpeed

Optional theme record (six hexadecimal RGB colors):
  theme;skyTop;skyBottom;accent;accentAlt;highlight;floor

Object record:
  object;kind;x;y;width;height;amplitude;phase;value

Supported kinds: solid, spike, moving_block, gravity_reverse, jump_pad,
air_jump_orb, speed_boost, speed_brake, collectible, checkpoint, finish.

Coordinates are world pixels in the 1280x720 reference space. x/y describe the
top-left corner; width/height must be positive. Moving blocks use amplitude
and phase for their vertical oscillation. Jump and speed triggers may use the
value field as a multiplier; other object kinds can leave it at zero.

The loader rejects malformed files and continues to later files. If the folder
contains no valid levels, the game uses its built-in three-level fallback.
