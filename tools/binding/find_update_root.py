"""Find direct/one-hop static references to a selected Minecraft class (read-only)."""
import argparse
import json
from pathlib import Path
from current_layout import Layout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--snapshot", type=Path)
    parser.add_argument("--minecraft", default="rustme/14919954431")
    parser.add_argument("--out", type=Path, default=Path("build/new-mc-roots.json"))
    args = parser.parse_args()
    snapshot = args.snapshot
    if snapshot is None:
        snapshot = Path(Path("build/current-update-capture.txt").read_text().strip()) / "offsets.json"
    layout = Layout(snapshot)
    try:
        target = layout.classes[args.minecraft]
        roots = []
        mirror_offset = 0xf8 if layout.memory.pool_offset == 0x128 else 0x70
        for name, schema in layout.schemas.items():
            if not name.startswith("rustme/"):
                continue
            try:
                mirror = layout.memory.q(layout.memory.q(layout.classes[name] + mirror_offset))
                if layout.memory.q(mirror + 16) != layout.classes[name]:
                    continue
            except ValueError:
                continue
            for field in schema["fields"]:
                if not field["access"] & 8 or not field["type"].startswith("L"):
                    continue
                try:
                    obj = layout.number(mirror + field["offset"]) << 3
                    if not obj:
                        continue
                    if layout.number(obj + 8) << 3 == target:
                        roots.append((name, field["name"], hex(obj), "direct"))
                        continue
                    if layout.name(obj).startswith("rustme/"):
                        for child in layout.fields(layout.name(obj)):
                            if child["access"] & 8 or not child["type"].startswith("L"):
                                continue
                            value = layout.number(obj + child["offset"]) << 3
                            if value and layout.number(value + 8) << 3 == target:
                                roots.append((name, field["name"], hex(obj), layout.name(obj), child["name"], hex(value)))
                except ValueError:
                    continue
        layout.memory.validate_start(layout.data["processStartUtcTicks"])
        args.out.write_text(json.dumps(roots, indent=2), encoding="utf-8")
        print(json.dumps({"processId": layout.data["processId"], "roots": len(roots)}))
    finally:
        layout.memory.close()

if __name__ == "__main__":
    main()
