Native profiles store validated semantic bindings, including numeric field storage.
The binder relocates class addresses on every launch and resolves field offsets by
name, signature and static/instance storage. It checks live camera, input and player
data through ReadProbe before publishing source and runtime session files.

The 2026-11-25 native profile restores the current build's core data reader. It
does not establish bindings for held items, projectile profiles, recoil, world
time, sprint, loot, fast shoot, skins or hit feedback. These are explicitly listed
in session.json. Heap addresses are discarded when rebinding.

Changing field offsets is supported when semantic identity and storage survive.
A renamed class or a changed numeric representation needs fresh semantic proof;
the discovery report alone never authorizes publishing guessed coordinates.

Unknown shuffled builds now enter native_discovery.py: it follows live root,
player, world and camera links, resolves GUI roles through inventory inheritance,
and checks native bounds against both camera-origin triples. If horizontal axes
are not oriented yet, the client resolves them through live OpenGL translation
votes. HUD coordinates remain unavailable until orientation is established.
Automatic discovery currently covers the native core, not every client module.
