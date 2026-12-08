/**
 * Layer 2 leftover mapping, Feature CMake glob, secret/storage
 * (docs/keel.md). A leftover path, a hand-listed Feature add_subdirectory,
 * or a Feature secret/storage hit must fail keel-check with Illegal structure
 * and name the legal path.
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
const SECRET =
  "firebase(?:-service-account|-adminsdk)?|TP_ADMIN(?:_EMAIL|_PASSWORD)?|pb-superuser|PocketBase"
const STORAGE =
  "JsonFileStore|QSaveFile|QSettings|\\bsqlite3?\\b|\\bofstream\\b|\\bfopen\\s*\\(|QIODevice::\\s*(?:WriteOnly|ReadWrite|Append)"
const FEATURE_GLOB = [
  'file(GLOB _tp_feature_lists CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/features/*/CMakeLists.txt")',
  "foreach(_tp_list IN LISTS _tp_feature_lists)",
  '    get_filename_component(_tp_dir "${_tp_list}" DIRECTORY)',
  '    add_subdirectory("${_tp_dir}")',
  "endforeach()",
  "",
].join("\n")
const TOOLS_ALLOW = [
  "tools/keel-check.ps1",
  "tools/keel-gate.json",
  "tools/verify.ps1",
  "tools/verify-ui.ps1",
  "tools/hook-require-model-tier.mjs",
  "tools/hook-block-destructive-git.mjs",
]

function write(dir, rel, body) {
  const full = join(dir, ...rel.split("/"))
  mkdirSync(join(full, ".."), { recursive: true })
  writeFileSync(full, body)
}

function gateJson(overrides = {}, omit = []) {
  const g = {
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
    leftover_map: "docs/keel-leftover-map.json",
    secret_pattern: SECRET,
    storage_pattern: STORAGE,
    ...overrides,
  }
  for (const key of omit) delete g[key]
  return JSON.stringify(g)
}

function leftoverMap(overrides = {}) {
  return {
    gone: ["pb/"],
    allow: ["docs/", ".github/", "CMakeLists.txt", ...TOOLS_ALLOW],
    ...overrides,
  }
}

function seedKernel(dir, opts = {}) {
  write(dir, "docs/keel.md", "Keel kernel\n")
  write(dir, "tools/keel-gate.json", (opts.gate || gateJson()) + "\n")
  write(
    dir,
    ".github/workflows/ci.yml",
    "keel-check.ps1\nverify.ps1\nverify-ui.ps1\n"
  )
  if (opts.cmake !== false) {
    write(dir, "CMakeLists.txt", opts.cmake || FEATURE_GLOB)
  }
  if (opts.map !== false) {
    write(
      dir,
      "docs/keel-leftover-map.json",
      JSON.stringify(opts.map || leftoverMap()) + "\n"
    )
  }
}

function seedFeature(dir, name) {
  write(dir, `features/${name}/CMakeLists.txt`, "project(feature)\n")
  write(
    dir,
    `features/${name}/verify.md`,
    HEADINGS.map((h) => h + "\n.\n").join("")
  )
}

function runCheck(dir, timeout = 60000) {
  return spawnSync("pwsh", ["-NoProfile", "-File", CHECK, "-RepoRoot", dir], {
    encoding: "utf8",
    timeout,
  })
}

function combined(proc) {
  return `${proc.stdout || ""}\n${proc.stderr || ""}`
}

describe("keel-check leftover mapping", { skip: process.platform !== "win32" }, () => {
  it("passes the product tree (expected)", () => {
    const proc = runCheck(root, 120000)
    assert.equal(proc.status, 0, combined(proc))
    assert.match(combined(proc), /keel-check: ok/)
  })

  it("fails a gone prefix file pb/pb_hooks/x.js (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-pb-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, "pb/pb_hooks/x.js", "module.exports = {}\n")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /pb\//)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails an empty leftover directory pb/ (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-pbd-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      mkdirSync(join(dir, "pb"))
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /pb\//)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails client/src/ even though client/ is a unique home (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-src-"))
    try {
      seedKernel(dir, {
        map: leftoverMap({ gone: ["client/src/"] }),
      })
      seedFeature(dir, "today")
      write(dir, "client/src/TodayViewModel.cpp", "int x;\n")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /client\/src/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails an extra root file not in allow (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-root-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, "scratch.ps1", "Write-Host hi\n")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /scratch\.ps1/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes a linked worktree, where .git is a file (expected)", () => {
    // In a linked git worktree .git is a file holding "gitdir: ...", not a
    // directory. The leftover scan skipped .git only inside the PSIsContainer
    // branch, so the file fell through to the mapping checks: no unique home,
    // not in allow, and never gitignored (git does not ignore its own store).
    // Every worktree therefore failed with ".git is not mapped", which is why
    // the 2026-09-03 B-2 gate run could not measure from a worktree at all.
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-gitfile-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, ".git", "gitdir: /nowhere/.git/worktrees/x\n")
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
      assert.match(combined(proc), /keel-check: ok/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails tools/extra.mjs when allow lists only the six tools files (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-tools-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, "tools/extra.mjs", "export {}\n")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /tools\/extra\.mjs/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes docs/ok.md when allow lists docs/ (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-docs-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(dir, "docs/ok.md", "ok\n")
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails closed on invalid leftover_map JSON (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-badj-"))
    try {
      seedKernel(dir, { map: false })
      seedFeature(dir, "today")
      write(dir, "docs/keel-leftover-map.json", "{not json")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails closed when leftover_map is set and the file is missing (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-miss-"))
    try {
      seedKernel(dir, { map: false })
      seedFeature(dir, "today")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("omitting leftover_map skips the leftover check (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-omit-"))
    try {
      seedKernel(dir, { gate: gateJson({}, ["leftover_map"]), map: false })
      seedFeature(dir, "today")
      write(dir, "pb/pb_hooks/x.js", "module.exports = {}\n")
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("product leftover map lists moved app/tests files as gone (expected)", () => {
    const map = JSON.parse(
      readFileSync(join(root, "docs/keel-leftover-map.json"), "utf8")
    )
    for (const rel of [
      "app/tests/tst_today_view_model.cpp",
      "app/tests/tst_leave_by_engine.cpp",
      "app/tests/tst_artwork_channel.cpp",
      "app/tests/qml/tst_theme.qml",
      "client/qml/theme/",
      "host/tests/shared/",
      "host/tools/vendor/",
      "app/tests/tst_link_boundary.cpp",
      "app/tests/fake/",
    ]) {
      assert.ok(map.gone.includes(rel), rel)
    }
  })

  it("fails an empty leftover directory app/tests/fake/ (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-left-fake-"))
    try {
      seedKernel(dir, {
        map: leftoverMap({ gone: ["app/tests/fake/"] }),
      })
      seedFeature(dir, "today")
      mkdirSync(join(dir, "app/tests/fake"), { recursive: true })
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /app\/tests\/fake/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("docs/keel.md leftover mapping fails now (expected)", () => {
    const spec = readFileSync(join(root, "docs/keel.md"), "utf8")
    assert.match(spec, /\| Leftover file mapping \| yes/)
  })
})

describe("keel-check Feature CMake glob", { skip: process.platform !== "win32" }, () => {
  it("fails unique-home add_subdirectory with no Feature glob (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-glob-none-"))
    try {
      seedKernel(dir, {
        cmake: [
          "add_subdirectory(kit)",
          "add_subdirectory(client)",
          "add_subdirectory(host)",
          "add_subdirectory(app)",
          "",
        ].join("\n"),
      })
      seedFeature(dir, "today")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /root CMakeLists\.txt does not glob Feature CMakeLists/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails add_subdirectory(features/today) with no glob (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-glob-hand-"))
    try {
      seedKernel(dir, { cmake: "add_subdirectory(features/today)\n" })
      seedFeature(dir, "today")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /root CMakeLists\.txt does not glob Feature CMakeLists/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes the live Feature glob lines (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-glob-ok-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails a Feature glob only inside message(...) (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-glob-msg-"))
    try {
      seedKernel(dir, {
        cmake:
          'message("file(GLOB _tp_feature_lists CONFIGURE_DEPENDS \\"${CMAKE_SOURCE_DIR}/features/*/CMakeLists.txt\\")")\n',
      })
      seedFeature(dir, "today")
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /root CMakeLists\.txt does not glob Feature CMakeLists/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("docs/keel.md Feature CMake joined from root fails now (expected)", () => {
    const spec = readFileSync(join(root, "docs/keel.md"), "utf8")
    assert.match(spec, /\| Feature CMake joined from root \| yes/)
  })
})

describe("keel-check secret_pattern / storage_pattern", { skip: process.platform !== "win32" }, () => {
  it("fails Feature PocketBase / TP_ADMIN_PASSWORD / firebase-service-account (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-sec-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/Leak.cpp",
        "void f() { /* PocketBase TP_ADMIN_PASSWORD firebase-service-account */ }\n"
      )
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /secret_pattern/)
      assert.match(text, /Legal path:/)
      assert.match(text, /Host/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails Feature JsonFileStore / QSaveFile / QIODevice::WriteOnly (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-sto-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/Store.cpp",
        "JsonFileStore s; QSaveFile f; f.open(QIODevice::WriteOnly);\n"
      )
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /storage_pattern/)
      assert.match(text, /Legal path:/)
      assert.match(text, /Client/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes LeaveByCache include and member (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-cache-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "leave-by")
      write(
        dir,
        "features/leave-by/LeaveByViewModel.cpp",
        '#include "LeaveByCache.h"\nLeaveByCache m_cache;\n'
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes QFile::exists (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-qfex-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/TodayViewModel.cpp",
        "#include <QFile>\nbool ok = QFile::exists(path);\n"
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes QIODevice::ReadOnly (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-rdonly-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "leave-by")
      write(
        dir,
        "features/leave-by/LeaveByWalkPack.cpp",
        "#include <QFile>\nQFile file(path); file.open(QIODevice::ReadOnly);\n"
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes TP_ARTWORK_PASSWORD forwarding (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-artpw-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/TodayViewModel.cpp",
        'setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));\n'
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("passes a One QFile open comment (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-qfcom-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "leave-by")
      write(
        dir,
        "features/leave-by/LeaveByWalkPack.h",
        "/// One QFile open. A path that does not exist.\n"
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails a Feature comment that names PocketBase (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-pbcom-"))
    try {
      seedKernel(dir)
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/TodayViewModel.cpp",
        "// PocketBase is Host\nint x;\n"
      )
      const proc = runCheck(dir)
      assert.notEqual(proc.status, 0, combined(proc))
      const text = combined(proc)
      assert.match(text, /Illegal structure/)
      assert.match(text, /secret_pattern/)
      assert.match(text, /Legal path:/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("omitting secret_pattern skips a PocketBase Feature file (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-keel-sec-omit-"))
    try {
      seedKernel(dir, { gate: gateJson({}, ["secret_pattern"]) })
      seedFeature(dir, "today")
      write(
        dir,
        "features/today/TodayViewModel.cpp",
        "// PocketBase is Host\nint x;\n"
      )
      const proc = runCheck(dir)
      assert.equal(proc.status, 0, combined(proc))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("product keel-gate.json ships leftover_map, secret_pattern, and storage_pattern (expected)", () => {
    const gate = JSON.parse(
      readFileSync(join(root, "tools/keel-gate.json"), "utf8")
    )
    assert.equal(typeof gate.leftover_map, "string")
    assert.match(gate.leftover_map, /keel-leftover-map\.json/)
    assert.equal(typeof gate.secret_pattern, "string")
    assert.notEqual(gate.secret_pattern, "")
    assert.equal(typeof gate.storage_pattern, "string")
    assert.notEqual(gate.storage_pattern, "")
  })
})
