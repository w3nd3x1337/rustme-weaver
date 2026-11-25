# Disabled Chams display-list experiment

Do not install the glCallList hook in the live client.

The GPU test validates body/armor list replay, silhouette bounds, an occluding depth buffer, visible-only mode, stale draw rejection, GL state restoration and unchanged world depth. It does not validate live model ownership or stability in RustMe.

Live run on 2026-11-23, process 13480: Chams remained disabled, captures and passes were both zero. The process exited within seconds. Windows Application event 1000 reports astraea.dll + 0x57aec, exception 0xc0000005, matching the earlier draw-hook failure. The new native hook is the suspected trigger; no causal proof is available.

The glCallList hook and player-geometry sampler were removed from the runtime. Chams is hidden and forced disabled. The captured live player renderers exposed 19 body lists and zero compiled standard armor lists. Custom armor coverage remains unresolved.
