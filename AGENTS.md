# Sony V860II-S V1.7

- Only work on the G1 Sony sample pinned in check_baseline.py. Check the original FRI before analysis. Keep original files and extracted images out of Git.
- Upstream reference at 6bc1508 lists ATxmega128 family, segmented Intel HEX inside the binary FRI. Driver documentation identifies ATxmega128A1U and USB 03EB:2FED. Several mounts share this ID. Do not select a model from USB alone.
- Treat input.c and the host simulator as a behavioral specification. No new standalone simulators. Do not count host results as AVR execution, a firmware build or a hardware test.
- Scope is on-camera dial, short MODE and TTL double SET. Preserve native lock, SYNC, zoom, test, menus, warnings, power limits, hot shoe, timing and bootloader.
- Record sample hash, address space, byte vs word units, original instructions and call-site evidence before accepting any mapping. Never reuse addresses from another model. Use only verified in-place edits with intact vendor checks. Never flash automatically.
