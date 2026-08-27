# Keel

Goal. A change must leave the tree well-organized so a future agent can find the right Feature. Do it right, not cheap. The Goal is header only. It does not fail a diff.

Keel is the architecture. A product annex (`docs/keel-<product>.md`) names Feature list, secrets, verify skill, app wiring files, and extra architectural principles this product adds. Do not put those facts in this file. Extra principles do not fork the seven rules. They do not fail a diff unless Layer 2 has a check for them.

The failer of record is the product CI gate named in `tools/keel-gate.json`. Layer 2 is `tools/keel-check.ps1` plus the product's configure, build, and tests. A rule fails the build only when that gate has a check for it. Layer 3 (Plumb, Bugbot) is not in the gate. Remainders assigned to Layer 3 do not fail the build.

This kernel's Feature and unique-home Entrypoints are `CMakeLists.txt`. Layer 2 is PowerShell 7 (`pwsh`). A product that is not CMake on Windows copies the nouns and writes a different checker. It does not fork the seven rules.

## Nouns

**Feature.** A slice of product work a person would name. It owns a folder of UI and use-cases. Product writes go through Client commands. Host-facing behavior uses the Host contract, not the remote client directly. A Feature does not open the database or write durable device files.

**Entrypoint.** A reserved file discovered by name. Feature folders are immediate children of `feature_root`. Each has `CMakeLists.txt` and `verify.md`. `client/CMakeLists.txt`, `host/CMakeLists.txt` when the product has a Host, `kit/CMakeLists.txt`, and `app/CMakeLists.txt` are unique homes included from root, not globbed. `client/verify.md` and, if `has_host`, `host/verify.md` are unique paths. Product CI is one reserved gate file whose path lives in `keel-gate.json`. Adding a Feature does not edit that file. Feature, Client, Host, kit, and app join the gate through their `CMakeLists.txt`.

Build Entrypoints are declarative sources and links. Feature build Entrypoints do not read secrets. Host configure may read named secret inputs listed in the annex.

App wiring files are named in the annex. Adding a Feature may add at most one ordered composition line per app wiring file. That is composition, not a product switch. A product switch is a new `if` on product behavior in a shared file.

**Client.** Durable device state and the executor of each named local write. Features originate commands. Client executes them. One Client per device. Role shapes, if the product has roles, differ. Host writes cache only by calling a Client command.

**Host.** Local code that owns the contract to another machine: typed API, credentials, eligibility, exporter, watcher. Never a Feature. Omit Host when there is no other machine (`has_host` false). Host executes remote publication. Client still executes local storage.

## Not nouns

**Kit.** Shared code with no product decisions and no durable state. Unique `kit/CMakeLists.txt` included from root.

**App wiring.** Process start, main window, packaging. Unique `app/CMakeLists.txt` included from root.

**Tests.** Live with their owner. That owner's `CMakeLists.txt` lists them. No shared per-class inventory. A hand-written test class list is leftover. Leftover mapping is a Layer 2 check when `leftover_map` is set.

## Rules

1. Illegal structure that Layer 2 can see fails CI, and the error names the legal path. A Feature folder that exists without `CMakeLists.txt`, Feature `verify.md`, or the `verify_headings` from `keel-gate.json` is incomplete and red immediately. Local scripts that are not the CI gate are not this rule. Leftover files fail Layer 2 when `keel-gate.json` `leftover_map` names a mapping manifest.

2. Each durable device value has one executor (Client) and one originating Feature or Host command. Features do not write storage themselves. Host executes remote publication, not Client.

3. A Feature is a folder. Client, Host, kit, and app wiring are legal homes for what they own. Shared files do not grow product switches.

4. Hookup: Feature `CMakeLists.txt` always, discovered by glob. Feature `verify.md` required as soon as the Feature folder exists. Unique home `CMakeLists.txt` files are included from root. `client/verify.md` and host verify when `has_host` are required at product-lock. One product CI gate file. App wiring: at most one ordered composition line per wiring file per Feature. Layer 2 fails root CMakeLists that does not glob Feature CMakeLists.

5. Device state has a Client. Another machine has a Host. Features talk to those only through those contracts. Features may import kit. Credentials and eligibility for the other machine are Host.

6. Allowed imports only:

   - app → Feature, Client, Host, kit
   - Feature → Client, Host, kit
   - Client → kit
   - Host → Client, kit

   Every other edge is illegal, including Feature → Feature and Feature → app. Layer 2 fails an illegal edge: quoted `#include`, QML `import` of a product URI, and live `target_link_libraries` / QML `DEPENDENCIES`.

7. Exceptions are narrow and explicit. They land as named architecture changes. A comment in a Feature PR is not an exception. Unnamed exceptions are Layer 3. Layer 3 is not in the gate, so they do not fail the build.

## What fails today

`tools/keel-check.ps1` plus the gate file in `keel-gate.json`.

| Check | Fails now |
| --- | --- |
| Kernel spec and gate json present. Gate file exists and contains the strings in `gate_must_contain` after dropping `#` comments (whole-line and inline). | yes |
| Feature folder under `feature_root` missing CMakeLists, verify.md, or verify headings in order | yes, if that folder exists |
| Feature sources matching `secret_pattern` or `storage_pattern` in `keel-gate.json` | yes, if that folder exists. Scan is `*.cpp` `*.cc` `*.cxx` `*.c++` `*.h` `*.hpp` `*.ps1` `*.cmake` `CMakeLists.txt`. Comments are not stripped. |
| Unique homes present and non-empty, `add_subdirectory` as its own live line from root, client/host verify.md | only when `product_lock` is true. Live line means after dropping `#[[ ]]` / `#[=[ ]=]` and `#` to end of line. `message("add_subdirectory(...)")` does not count. |
| Per-Feature jobs listed in the gate file | no |
| Import DAG | yes. Quoted `#include` resolving to another home, QML `import` of a product URI, and live `target_link_libraries` / QML `DEPENDENCIES` after dropping `#` comments. |
| Leftover file mapping | yes. `leftover_map` when present. Walk files and directories against gone and allow. |
| Feature CMake joined from root | yes |
| Composition line, product switches, writer origin, unnamed exceptions, verify recipe quality | no. Layer 3, not in the gate |

`product_lock` in `keel-gate.json` is a boolean. Flip it when unique homes exist on disk and root CMake includes them with a live `add_subdirectory` line each. It does not mean leftover mapping or Feature-lock. The import DAG, leftover mapping, and Feature CMake glob are separate checks and do not wait on `product_lock`. Layer 2 reads quoted includes, QML product URIs, and live `target_link_libraries` / QML `DEPENDENCIES`. It does not evaluate CMake generator expressions. `leftover_map`, when present, enables leftover mapping.

`unique_homes` is a JSON array compared as a set, case-insensitive: `client`, `kit`, `app`, and `host` only when `has_host` is true. A single comma-joined string is illegal. `feature_root`, `gate_file`, and `leftover_map` are relative paths under the repo (`..` and NUL are illegal; `.` segments are dropped). `gate_must_contain` and `verify_headings` are JSON arrays, not a lone string. Optional `secret_pattern` / `storage_pattern`: omit the key, or a regex string (including `""`). Optional `leftover_map`: omit the key, or a relative path to a JSON object with `gone` and `allow`. JSON `null` is illegal. A pattern that does not finish a match in one second fails. `verify.md` headings are ATX-shaped lines (`## ` with up to three leading spaces and an optional closing run of `#`), matched in order and case. That is not a CommonMark parse: fenced blocks still count. Hidden Feature folders are still Features. `feature_root` and Feature folders may not be reparse points.

Required `keel-gate.json` keys: `product_lock`, `has_host`, `feature_root`, `unique_homes`, `gate_file`, `gate_must_contain`, `verify_headings`. Optional: `secret_pattern`, `storage_pattern`, `leftover_map`.

The gate runs when the VCS runs it (push, pull request). Making that check required to merge is a VCS setting. This kernel does not assume branch protection exists.

## Reserved names

| File | How it is found | When Layer 2 requires it |
| --- | --- | --- |
| `<feature_root>/<name>/CMakeLists.txt` | glob | as soon as the Feature folder exists |
| `<feature_root>/<name>/verify.md` | glob | as soon as the Feature folder exists |
| `client/CMakeLists.txt` | unique, `add_subdirectory` from root | product-lock |
| `host/CMakeLists.txt` | unique, `add_subdirectory` from root | product-lock and `has_host` |
| `kit/CMakeLists.txt` | unique, `add_subdirectory` from root | product-lock |
| `app/CMakeLists.txt` | unique, `add_subdirectory` from root | product-lock |
| `client/verify.md` | unique path | product-lock, present and non-empty |
| `host/verify.md` | unique path | product-lock and `has_host`, present and non-empty |
| Gate file | path in `keel-gate.json` | now |

Feature folder names are chosen in the product's Feature-to-target map, not here.

## Feature verify.md

The shared baseline and heading list live in the product verify skill named by the annex. `keel-gate.json` `verify_headings` is what Layer 2 checks, in that order and case, as a subsequence of ATX-shaped `## ` lines. Recipe quality is Layer 3 and does not fail the build. Role-conditional Features, if the product has roles, must cover those roles in `verify.md`. That coverage is Layer 3. User-visible routes are user paths.

## Locks

**Feature-lock.** That Feature's files are mapped. Annex blockers for that Feature are empty. `CMakeLists.txt` and `verify.md` are present. Folder-local Rule 1 is already red if those files are missing.

**Product-lock** (the milestone). Every product source, test, resource, and packaging file maps to Feature, Client, Host, kit, or app wiring. Every Feature is Feature-locked. Unique CMakeLists are present and included from root. Client verify, and host verify when `has_host`, are present and non-empty. The product CI gate is green. Mapping of leftover files is part of this definition. Layer 2 reads the annex-named manifest when `leftover_map` is present.

The `product_lock` boolean in `keel-gate.json` is only the unique-home subset of that milestone. A green run with `product_lock=true` does not mean the product is Product-locked.

## Layers

Layers name where a rule lives. They do not each run.

1. Architecture. This spec and the product annex. Extra principles in the annex. Named exception artifacts.
2. Static analysis. The runner is CI. See What fails today.
3. Rules and Bugbot. Writer origin when types cannot hold it. Product switches in shared files. Unnamed exceptions. Bugbot for defects. Not in the gate.
4. Skills. How to add a Feature. Shared verify baseline. CI yaml is not edited to list the Feature. `setup-keel` instantiates this kernel for a new product.
5. Style. Choices that do not change correctness. If a machine can catch it, it is not style.

## New product

Copy this kernel. Write a product annex. The annex may add architectural principles the kernel does not have. Fill `tools/keel-gate.json`. Copy `tools/keel-check.ps1`. Write one CI gate that runs that script, then configure, build, and test. The `setup-keel` skill is the checklist and carries the annex, gate json, and CI stubs. Do not fork the seven rules.
