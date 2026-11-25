"""Read-only validation of confirmed Rustme 2026-11-24 bindings.
Does not publish session.json or inject a DLL.
"""
import argparse
import json
import math
import struct
from pathlib import Path
from current_layout import Layout

BOUNDS = (
    ("AHc", "tHc", 0), ("sHc", "yHc", 4), ("qHc", "wHc", 37),
    ("uHc", "xHc", 53), ("zHc", None, 52), ("vHc", "rHc", 14),
)
ROLES = {
    "minecraft": "rustme/14919954431", "entity": "rustme/691032855812",
    "root": "rustme/1947100171", "rootOwner": "rustme/8299022659",
    "world": "rustme/87251875229", "bounds": "rustme/6262183514",
    "renderer": "rustme/9752619080170", "camera": "rustme/773211430913",
}

class CurrentBindings:
    def __init__(self, layout):
        self.l = layout
        if layout.memory.pool_offset != 0x128:
            raise ValueError("Not the confirmed JVM layout")

    def mirror(self, name):
        k = self.l.classes[name]
        obj = self.l.number(self.l.number(k + 0xf8, "<Q"), "<Q")
        if self.l.name(obj) != "java/lang/Class" or self.l.number(obj + 16, "<Q") != k:
            raise ValueError("Class mirror mismatch")
        return obj

    def client(self):
        cl = self.l.schemas[ROLES["root"]]
        f = next(f for f in cl["fields"] if f["name"] == "qbd" and f["access"] & 8)
        owner = self.l.number(self.mirror(ROLES["root"]) + f["offset"]) << 3
        if self.l.name(owner) != ROLES["rootOwner"]:
            raise ValueError("Root owner mismatch")
        mc = self.l.ref(owner, "kjb")
        if self.l.name(mc) != ROLES["minecraft"]:
            raise ValueError("Minecraft mismatch")
        return mc

    def boxed(self, obj, field):
        box = self.l.ref(obj, field)
        name = self.l.name(box)
        if name == "java/lang/Integer":
            return self.l.number(box + 12)
        if name == "java/lang/Long":
            return self.l.number(box + 16, "<Q")
        raise ValueError("Unexpected numeric box: " + name)

    def decoded(self, obj, low, high, rotation):
        bits = self.boxed(obj, low)
        if high:
            bits |= self.boxed(obj, high) << 32
        bits = ((bits >> rotation) | (bits << (64 - rotation))) & ((1 << 64) - 1)
        value = struct.unpack("<d", bits.to_bytes(8, "little"))[0]
        if not math.isfinite(value) or abs(value) > 10000000:
            raise ValueError("Invalid coordinate")
        return value

    def bounds(self, player):
        box = self.l.ref(self.l.ref(player, "SCb"), "byte")
        if self.l.name(box) != ROLES["bounds"]:
            raise ValueError("Bounds class mismatch")
        values = [self.decoded(box, *rule) for rule in BOUNDS]
        extent = [values[i + 3] - values[i] for i in range(3)]
        if not all(0 < size < 4 for size in extent):
            raise ValueError("Invalid player bounds extent")
        if self.l.ref(self.l.ref(player, "SCb"), "byte") != box:
            raise ValueError("Bounds changed while reading")
        return values

    def camera(self):
        mirror = self.mirror(ROLES["camera"])
        result = {}
        for f in self.l.schemas[ROLES["camera"]]["fields"]:
            if not f["access"] & 8 or not f["type"].startswith("L"):
                continue
            obj = self.l.number(mirror + f["offset"]) << 3
            if not obj:
                continue
            name = self.l.name(obj)
            if name == "java/nio/DirectFloatBufferU" and self.l.number(obj + 32) == 16:
                values = struct.unpack("<16f", self.l.memory.read(self.l.number(obj + 16, "<Q"), 64))
                if not all(math.isfinite(v) for v in values):
                    continue
                if abs(values[11] + 1) < .01 and abs(values[15]) < .01:
                    result["projection"] = {"field": f["name"], "values": values}
                elif abs(values[15] - 1) < .01:
                    result["view"] = {"field": f["name"], "values": values}
            elif name == "java/nio/DirectIntBufferU":
                viewport = struct.unpack("<4i", self.l.memory.read(self.l.number(obj + 16, "<Q"), 16))
                if viewport[:2] == (0, 0) and all(100 <= n <= 32768 for n in viewport[2:]):
                    result["viewport"] = {"field": f["name"], "values": viewport}
        if set(result) != {"projection", "view", "viewport"}:
            raise ValueError("Camera matrices or viewport missing")
        return result

    def probe(self):
        mc = self.client()
        local = self.l.ref(mc, "BJ")
        world = self.l.ref(self.l.ref(local, "ICb"), "abstract")
        if self.l.name(world) != ROLES["world"]:
            raise ValueError("World mismatch")
        players = self.l.array_list(self.l.ref(world, "nTc"))
        if local not in players:
            raise ValueError("Local player missing from world")
        rows = []
        for player in players:
            if self.l.ref(self.l.ref(player, "ICb"), "abstract") != world:
                raise ValueError("Player world mismatch")
            rows.append({"object": hex(player), "local": player == local, "bounds": self.bounds(player)})
        renderer = self.l.ref(self.l.ref(mc, "sJ"), "switch")
        if self.l.name(renderer) != ROLES["renderer"]:
            raise ValueError("Renderer mismatch")
        origins = [[self.decoded(renderer, name, None, rotation) for name, rotation in axis] for axis in (
            (("Nbb", 37), ("Ebb", 9), ("lRg", 23)),
            (("Fbb", 14), ("hRg", 12), ("kRg", 4)),
        )]
        camera = self.camera()
        if self.client() != mc or self.l.ref(mc, "BJ") != local:
            raise ValueError("Client changed while reading")
        return {"processId": self.l.data["processId"], "processStartUtcTicks": self.l.data["processStartUtcTicks"],
                "status": "read-only-core-validated", "runtimeReady": False,
                "metadata": {"pool": 0x128, "fieldStatus": 0x238, "super": 0xa0, "mirror": 0xf8},
                "roles": {key: {"name": name, "klass": hex(self.l.classes[name])} for key, name in ROLES.items()},
                "players": rows, "origins": origins, "camera": camera,
                "boundsRules": BOUNDS,
                "remaining": ["native runtime migration", "module-specific bindings", "build and runtime validation"]}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--snapshot", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    layout = Layout(args.snapshot)
    try:
        report = CurrentBindings(layout).probe()
        args.out.write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(json.dumps({"status": report["status"], "players": len(report["players"]),
                          "viewport": report["camera"]["viewport"]["values"], "runtimeReady": False}))
    finally:
        layout.memory.close()

if __name__ == "__main__":
    main()
