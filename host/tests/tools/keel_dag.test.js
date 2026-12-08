/**
 * Layer 2 Import DAG (docs/keel.md Rule 6).
 *
 * A Feature, Client, Host, kit, or app file that imports the wrong home
 * must fail keel-check with Illegal structure, and the error must name
 * the legal path. Until this check exists, a Client include of a Feature
 * header is silent.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import {
  mkdirSync,
  mkdtempSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const CHECK = join(root, "tools/keel-check.ps1")
const HEADINGS = [
  "## Sub-features",
  "## How to get to it (user POV)",
  "## Gotchas",
]

function write(dir, rel, body) {
  const full = join(dir, ...rel.split("/"))
  mkdirSync(join(full, ".."), { recursive: true })
  writeFileSync(full, body)
}

function gateJson() {
  return JSON.stringify({
    product_lock: false,
    has_host: true,
    feature_root: "features",
    unique_homes: ["client", "host", "kit", "app"],
    gate_file: ".github/workflows/ci.yml",
    gate_must_contain: ["keel-check.ps1", "verify.ps1", "verify-ui.ps1"],
    verify_headings: [
      "Sub-features",
      "How to get to it (user POV)",
      "Gotchas",
    ],
  })
}

function seedKernel(dir) {
  write(dir, "docs/keel.md", "Keel kernel\n")
  write(dir, "tools/keel-gate.json", gateJson() + "\n")
  write(
    dir,
    ".github/workflows/ci.yml",
    "keel-check.ps1\nverify.ps1\nverify-ui.ps1\n"
  )
  write(
    dir,
    "CMakeLists.txt",
    [
      'file(GLOB _tp_feature_lists CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/features/*/CMakeLists.txt")',
      "foreach(_tp_list IN LISTS _tp_feature_lists)",
      '    get_filename_component(_tp_dir "${_tp_list}" DIRECTORY)',
      '    add_subdirectory("${_tp_dir}")',
      "endforeach()",
      "",
    ].join("\n")
  )
}

function seedFeature(dir, name) {
  write(dir, `features/${name}/CMakeLists.txt`, "project(feature)\n")
  write(dir, `features/${name}/verify.md`, HEADINGS.map((h) => h + "\n.\n").join(""))
}

function runCheck(dir) {
  return spawnSync(
    "pwsh",
    ["-NoProfile", "-File", CHECK, "-RepoRoot", dir],
    { encoding: "utf8", timeout: 60000 }
  )
}

function combined(proc) {
  return `${proc.stdout || ""}\n${proc.stderr || ""}`
}

describe("keel-check RepoRoot", { skip: process.platform !== "win32" }, () => {
  it("normalizes RepoRoot to Get-Item FullName (expected)", () => {
    const src = readFileSync(CHECK, "utf8")
    assert.match(
      src,
      /\$RepoRoot\s*=\s*\(Get-Item\s+-LiteralPath\s+\$resolved\s+-Force\)\.FullName/,
      "RepoRoot no longer uses Get-Item FullName; Windows 8.3 TEMP will read as outside the repo"
    )
  })
})

describe("keel-check Import DAG", { skip: process.platform !== "win32" }, () => {
  it("fails Client including a Feature header (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-dag-cf-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, "features/today/TodayApi.h", "struct TodayApi {};\n")
      write(dir, "client/Leak.cpp", '#include "TodayApi.h"\n')
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /client\/Leak\.cpp/)
      assert.match(text, /feature:today|features\/today/)
      assert.match(text, /Legal path:/)
      assert.match(text, /kit/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails Feature including another Feature header (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-dag-ff-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      seedFeature(dir, "leave-by")
      write(dir, "features/leave-by/LeaveByEngine.h", "struct LeaveByEngine {};\n")
      write(dir, "features/today/TodayViewModel.cpp", '#include "LeaveByEngine.h"\n')
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /features\/today\/TodayViewModel\.cpp/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails Client linking a Feature library (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-dag-cl-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/CMakeLists.txt",
        "qt_add_library(TripPlannerToday STATIC Today.cpp)\n"
      )
      write(
        dir,
        "client/CMakeLists.txt",
        "qt_add_library(TripPlannerClient STATIC Client.cpp)\n" +
          "target_link_libraries(TripPlannerClient PUBLIC TripPlannerToday)\n"
      )
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /client\/CMakeLists\.txt/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes Feature including Client and kit (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-dag-ok-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, "client/ITripRepository.h", "class ITripRepository;\n")
      write(dir, "kit/TimeDomain.h", "struct TimeDomain;\n")
      write(
        dir,
        "features/today/TodayViewModel.cpp",
        '#include "ITripRepository.h"\n#include "TimeDomain.h"\n'
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes the product tree (expected)", () => {
    const proc = runCheck(root)
    assert.equal(proc.status, 0, combined(proc))
    assert.match(combined(proc), /keel-check: ok/)
  })

  it("docs/keel.md Rule 6 still names the allowed edges (expected)", () => {
    const spec = readFileSync(join(root, "docs/keel.md"), "utf8")
    assert.match(spec, /app → Feature, Client, Host, kit/)
    assert.match(spec, /Feature → Client, Host, kit/)
    assert.match(spec, /Client → kit/)
    assert.match(spec, /Host → Client, kit/)
    assert.match(spec, /\| Import DAG \| yes/)
  })
})
