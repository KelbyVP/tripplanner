/**
 * Ticket 44. Memories screen regions and the view-model parts behind them.
 * MemoriesViewModel keeps the QML calls and forwards each one.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

const parts = [
  ["MemoriesListVM", "m_list"],
  ["MemoryDetailVM", "m_detail"],
  ["MemoryOverlayState", "m_overlay"],
  ["PeopleVM", "m_people"],
  ["ReviewTrayVM", "m_review"],
  ["VoyageStatsVM", "m_voyage"],
  ["MemoriesBackupVM", "m_backup"],
  ["ShareGate", "m_share"],
  ["MemoriesCopy", "m_copy"],
]

function bodiesOf(cpp) {
  const out = []
  let i = 0
  while (i < cpp.length) {
    const at = cpp.indexOf("MemoriesViewModel::", i)
    if (at < 0)
      break
    const line = cpp.lastIndexOf("\n", at) + 1
    let p = at
    let paren = 0
    let seen = false
    while (p < cpp.length) {
      const ch = cpp[p]
      if (ch === "(") {
        paren += 1
        seen = true
      } else if (ch === ")") {
        paren -= 1
      } else if (ch === "{" && seen && paren === 0) {
        break
      }
      p += 1
    }
    const name = cpp.slice(at + "MemoriesViewModel::".length, cpp.indexOf("(", at)).trim()
    let depth = 0
    let q = p
    while (q < cpp.length) {
      const ch = cpp[q]
      if (ch === "{")
        depth += 1
      else if (ch === "}") {
        depth -= 1
        if (depth === 0) {
          q += 1
          break
        }
      }
      q += 1
    }
    out.push({ name, body: cpp.slice(p, q), sig: cpp.slice(line, p) })
    i = q
  }
  return out
}

describe("memories split", () => {
  it("owns the nine parts on the memories target", () => {
    const header = read("client/memories/MemoriesViewModel.h")
    const cmake = read("client/CMakeLists.txt")
    const target = cmake.slice(cmake.indexOf("qt_add_library(TripPlannerMemories"))
    for (const [name, field] of parts) {
      assert.match(header, new RegExp("friend class " + name + ";"))
      assert.match(header, new RegExp(name + " " + field + ";"))
      assert.match(target, new RegExp("memories/" + name + "\\.cpp"))
      assert.match(read("client/memories/" + name + ".h"), new RegExp("class " + name + " : public QObject"))
      assert.match(read("client/memories/" + name + ".cpp"), new RegExp(name + "::"))
    }
  })

  it("forwards the parent and keeps enroll on PeopleVM", () => {
    const cpp = read("client/memories/MemoriesViewModel.cpp")
    const people = read("client/memories/PeopleVM.cpp")
    assert.match(cpp, /void MemoriesViewModel::refresh\(\)\s*\{\s*m_list\.refresh\(\);\s*\}/)
    assert.match(cpp, /m_share\.shareDay\(dayDate\);/)
    assert.match(cpp, /ShareGate::setProduction\(screening\);/)
    assert.doesNotMatch(cpp, /FaceSignature::compute/)
    assert.doesNotMatch(cpp, /void MemoriesViewModel::rebuild\(/)
    assert.match(people, /void PeopleVM::enrollPerson\(const QString &userId, const QVariantList &photos\)/)
    assert.match(
      people,
      /void PeopleVM::enrollPerson\(const QString &userId,\s*const QVector<EnrollmentPhoto> &photos\)/,
    )
    assert.match(people, /FaceSignature::compute\(take\)/)
    assert.match(people, /addGallery\(userId, take\.first\(\)\.embedding\)/)
    assert.match(cpp, /m_people\.enrollPerson\(userId, photos\);/)
    for (const fn of bodiesOf(cpp)) {
      if (fn.name === "MemoriesViewModel" || fn.name === "create")
        continue
      const semis = fn.body.split(";").length - 1
      assert.equal(semis, 1, fn.name + " is a one-line forward")
    }
  })

  it("splits the screen into list, detail, and people", () => {
    const screen = read("client/qml/MemoriesScreen.qml")
    assert.match(screen, /MemoriesListRegion\s*\{/)
    assert.match(screen, /MemoriesDetailRegion\s*\{/)
    assert.match(screen, /MemoriesPeopleRegion\s*\{/)
    assert.match(screen, /driveOffer\.height/)
    assert.match(read("client/qml/MemoriesListRegion.qml"), /objectName: "memoriesList"/)
    assert.match(read("client/qml/MemoriesListRegion.qml"), /import QtMultimedia/)
    assert.match(read("client/qml/MemoriesDetailRegion.qml"), /Memories\.trashItems/)
    assert.match(read("client/qml/MemoriesPeopleRegion.qml"), /Memories\.enrollLabel/)
    assert.doesNotMatch(screen, /import QtMultimedia/)
    const verify = read("tools/verify.ps1")
    const skin = verify.indexOf('"host/tests/schema/skin_view_models.test.js"')
    const here = verify.indexOf('"host/tests/schema/memories_split.test.js"')
    assert.ok(skin >= 0 && here > skin)
  })
})
