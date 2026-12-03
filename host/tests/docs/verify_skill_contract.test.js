/**
 * The verify-tripplanner skill names the same app the tree builds.
 *
 * WHY THIS EXISTS
 * ---------------
 * The skill tells an agent the Android package, the five tab pages, and that
 * Money has no navy sample. Those facts already live in CMakeLists.txt,
 * kit/DestinationCatalogue.cpp, and tp-verify.ps1. A skill that drifts sends
 * the next drive at a package or a page the app does not have.
 *
 * Read-only. It parses the skill, the script, the catalogue, and the manifest.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const PAGES = ["memories", "money", "pack", "ports", "today"]

function read(rel) {
  return readFileSync(join(root, rel), "utf8")
}

describe("verify-tripplanner skill matches the app", () => {
  it("uses the Android package and activity the tree already names", () => {
    const cmake = read("CMakeLists.txt")
    const named = cmake.match(/set\(TP_ANDROID_PACKAGE_NAME "([^"]+)"\)/)
    assert.ok(named, "root CMakeLists.txt has no TP_ANDROID_PACKAGE_NAME")
    const pkg = named[1]
    const skill = read(".cursor/skills/verify-tripplanner/SKILL.md")
    const manifest = read("app/android/AndroidManifest.xml")
    const install = read("app/tools/android-install.ps1")
    assert.ok(skill.includes(pkg), "skill package drifted from CMakeLists.txt")
    assert.match(manifest, new RegExp('package="' + pkg + '"'))
    const activity = "org.qtproject.qt.android.bindings.QtActivity"
    assert.ok(skill.includes(activity), "skill activity drifted")
    assert.ok(install.includes(pkg + "/" + activity), "install command drifted")
  })

  it("drives the tab pages the catalogue and the script name", () => {
    const catalogue = read("kit/DestinationCatalogue.cpp")
    const tabsStart = catalogue.indexOf("DestinationCatalogue::tabs()")
    const tabsEnd = catalogue.indexOf("DestinationCatalogue::overlays()")
    assert.ok(tabsStart >= 0 && tabsEnd > tabsStart, "tabs() was not found")
    const tabs = catalogue.slice(tabsStart, tabsEnd)
    const tabPages = [...tabs.matchAll(/\.page = QStringLiteral\("([^"]+)"\)/g)]
      .map((m) => m[1])
      .sort()
    assert.deepEqual(tabPages, PAGES)

    const script = read(".cursor/skills/verify-tripplanner/scripts/tp-verify.ps1")
    const validate = script.match(/\[ValidateSet\(([^\]]+)\)\]\s*\[string\]\$Page\b/)
    assert.ok(validate, "tp-verify.ps1 has no page ValidateSet")
    const scriptPages = [...validate[1].matchAll(/"([^"]+)"/g)].map((m) => m[1]).sort()
    assert.deepEqual(scriptPages, PAGES)

    const skill = read(".cursor/skills/verify-tripplanner/SKILL.md")
    const skillPages = [...skill.matchAll(/^\| (today|ports|pack|money|memories) \| Ctrl\+/gm)]
      .map((m) => m[1])
      .sort()
    assert.deepEqual(skillPages, PAGES)
  })

  it("leaves Money without a navy sample, matching the skill", () => {
    const script = read(".cursor/skills/verify-tripplanner/scripts/tp-verify.ps1")
    const start = script.indexOf("$script:Sample")
    const end = script.indexOf("$script:Chord")
    assert.ok(start >= 0 && end > start, "sample table was not found")
    const keys = [...script.slice(start, end).matchAll(/^\s+([A-Za-z]+)\s+=/gm)]
      .map((m) => m[1])
      .sort()
    assert.deepEqual(keys, ["memories", "pack", "ports", "today"])
    const skill = read(".cursor/skills/verify-tripplanner/SKILL.md")
    assert.match(skill, /`money` has no row/)
  })
})
