"""creatures - the abyss's brood on the universal rig (docs/LORE.md): never like the playable characters.

They reuse the humanoid skeleton and its animations, but not its shape. Each has a body sculpted as one skin
(tools/blender/flesh.py) and hard parts on it, all skinned to the shared bones. They are built in `brood/`:
`common.py` (limbs, claws, horns, rocks, cloth), `beasts.py`, `brutes.py` and `spirits.py`.

    blender -b --python assets-src/custom/creatures.py -- OUT_DIR [NAME ...] [--no-preview]

Writes OUT_DIR/crt_<name>.glb and three previews next to it (crt_<name>_0..2.png).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "..", "tools", "blender")]
from brood import beasts, brutes, spirits  # noqa: E402

BUILDS = {
    # Ordinary
    "crawler": beasts.crawler, "skitterer": beasts.skitterer, "stalker": beasts.stalker, "lancer": beasts.lancer,
    "carapace": brutes.carapace, "spitter": brutes.spitter, "husk": brutes.husk, "golem": brutes.golem,
    "echo": spirits.echo, "shade": spirits.shade,
    # Bosses (the game scales them up)
    "gilded": beasts.gilded, "shellback": brutes.shellback, "colossus": brutes.colossus, "matron": spirits.matron,
    "weaver": spirits.weaver, "warden": spirits.warden,
}

args = sys.argv[sys.argv.index("--") + 1:]
names = [a for a in args[1:] if not a.startswith("--")]
unknown = [n for n in names if n not in BUILDS]
if unknown:
    sys.exit(f"Unknown creature: {', '.join(unknown)}. There are: {', '.join(BUILDS)}")
for name in names or BUILDS:
    BUILDS[name]().save(args[0], preview="--no-preview" not in args)
