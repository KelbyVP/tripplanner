/**
 * A client library that includes a kvp/ header must link the vendored library
 * that owns it, or the desktop and Android builds stop at the include.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("platform library links the core kernel", () => {
  it("PlatformServices includes kvp/core and its library links TripPlannerCoreKernel (error)", () => {
    assert.match(read("client/platform/PlatformServices.cpp"), /#include <kvp\/core\/deviceid\.h>/)
    assert.match(
      read("client/CMakeLists.txt"),
      /target_link_libraries\(TripPlannerPlatform PUBLIC[^)]*TripPlannerCoreKernel/
    )
  })
})
