# Compilation log: primitive math consolidation

Date: 2026-12-15
Working dir: vmec/external/tachyon_library/source

## Command pattern (per probe)

```sh
cd /local/repos/vmec_repo/vmec/external/tachyon_library/source
g++ -std=c++20 -fsyntax-only -I. /tmp/opencode/final_check.cpp
```

`-fsyntax-only` = no codegen/linking; the probes only verify the headers
parse and the functions type-check. Probes live outside the repo
(`/tmp/opencode/`) so nothing extra lands in version control.

## Probe: final_check.cpp (2026-12-15, after POSIT fix)

Exercises: square_root, power, in_range (both direct and wrapper forms),
minimum, clamp_i32, absolute, to_radians, transfer_quantity,
transfer_quantity_all, array_2d_index, v2_i64.

Result: exit 0, no diagnostics.
