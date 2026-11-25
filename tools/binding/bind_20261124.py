"""Prepare a validated 2026-11-24 core session in an explicit staging directory."""
import argparse
import json
import re
import subprocess
from pathlib import Path
from current_layout import Layout
from probe_layout_20261124 import CurrentBindings, ROLES
from bind_current import ROLES as STANDARD_ROLES


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--snapshot", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    args = p.parse_args()
    l = Layout(args.snapshot)
    try:
        # A moving entity can swap its bounds between two read-only samples.
        # Retry only this explicit transient condition; identity/schema errors remain fatal.
        for attempt in range(5):
            try:
                report = CurrentBindings(l).probe()
                break
            except ValueError as error:
                if str(error) != "Bounds changed while reading" or attempt == 4:
                    raise
        profile_name = "ru/rustme/network/gun/FireProfilePacketData"
        output = subprocess.check_output(["tools/binding/FieldDump.exe", profile_name, "--pid", str(l.data["processId"]), "--all"], text=True, encoding="utf-8", errors="replace")
        profile_fields = []
        for line in output.splitlines():
            match = re.match(r"\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)\s*$", line)
            if match:
                profile_fields.append({"name": match[4], "type": match[3], "offset": int(match[2], 16), "access": 8 if match[1] else 0})
        required = {"hipPitchModifier", "hipYawModifier", "hipKick", "adsPitchModifier", "adsYawModifier", "adsKick"}
        if not required <= {f["name"] for f in profile_fields if f["type"] == "F" and not f["access"] & 8}:
            raise ValueError("Incomplete recoil profile schema")
        l.schemas[profile_name] = {"name": profile_name, "klass": hex(l.classes[profile_name]), "superKlass": hex(l.memory.q(l.classes[profile_name] + l.memory.super_offset)), "fields": profile_fields}
        source = Path("src/client/game/game.cpp").read_text(encoding="utf-8-sig")
        session = {key: "0x0" for key in re.findall(r'number\("([^"\n]+)"\)', source)}
        for key, name in STANDARD_ROLES.items():
            if not name.startswith("rustme/") and name in l.classes:
                session[key] = hex(l.classes[name])
        role_keys = {"minecraft": "minecraftKlass", "entity": "entityBaseKlass", "bounds": "boundsKlass",
                     "renderer": "renderManagerKlass", "camera": "cameraKlass", "root": "layoutRootKlass",
                     "rootOwner": "layoutRootOwnerKlass", "world": "worldBaseKlass"}
        for role, key in role_keys.items():
            session[key] = hex(l.classes[ROLES[role]])
        for key, name in {"boxedIntegerKlass": "java/lang/Integer", "boxedLongKlass": "java/lang/Long"}.items():
            session[key] = hex(l.classes[name])
        for key, name in {"itemStackKlass": "rustme/14070338776551", "nbtMapKlass": "it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap", "hitOwnerKlass": "rustme/646068273752", "hitMarkerKlass": "rustme/506920989477"}.items():
            session[key] = hex(l.classes[name])
        session.update(processId=l.data["processId"], processStartUtcTicks=l.data["processStartUtcTicks"],
                       klassBase="0x0", klassShift=3, oopShift=3, arrayListSize=16, arrayListData=20,
                       layoutVersion=20261124, sourceDump=str(args.snapshot.resolve()),
                       migrationStatus="core-read-only-staging", runtimeReady=False)
        session["fireHolderKlass"] = hex(l.classes["rustme/29214633660088"])
        session["fireHolderKlassField"] = "Bsd"
        session["fireProfileKlass"] = hex(l.classes[profile_name])
        holder_field = next(f for f in l.schemas["rustme/29214633660088"]["fields"] if f["name"] == "Bsd" and f["access"] & 8)
        holder_mirror = CurrentBindings(l).mirror("rustme/29214633660088")
        active_profile = l.number(holder_mirror + holder_field["offset"]) << 3
        if active_profile and l.name(active_profile) != profile_name:
            raise ValueError("Active fire profile identity mismatch")
        session["timerKlass"] = hex(l.classes["rustme/670022071641078"])
        session["skinLoaderKlass"] = hex(l.classes["rustme/46759191893971"])
        session["layoutRootStaticOffset"] = next(f["offset"] for f in l.schemas[ROLES["root"]]["fields"] if f["name"] == "qbd" and f["access"] & 8)
        session["liveFields"] = ";".join(f"{int(c['klass'], 16)},{f['offset']},{f['name']}" for c in l.schemas.values() for f in c["fields"] if re.fullmatch(r"[A-Za-z0-9_$]+", f["name"]))
        session["liveRefs"] = ";".join(f"{int(c['klass'], 16)},{f['offset']}" for c in l.schemas.values() for f in c["fields"] if not f["access"] & 8 and f["type"].startswith(("L", "[")))
        l.memory.validate_start(l.data["processStartUtcTicks"])
        args.out.mkdir(parents=True, exist_ok=True)
        (args.out / "session.json").write_text(json.dumps(session, indent=2), encoding="utf-8")
        (args.out / "validation.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(json.dumps({"processId": session["processId"], "players": len(report["players"]), "out": str(args.out), "runtimeReady": False}))
    finally:
        l.memory.close()

if __name__ == "__main__":
    main()
