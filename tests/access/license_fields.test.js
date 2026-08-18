/**
 * Live sources licensing fields and attribution checks. Superuser only.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  authAdmin,
  makeStamp,
  errStatus,
  errText,
} from "../support/harness.js"

const ATTRIB_TOKEN = "source attribution is required"
const MAY_STORE_TOKEN = "sources.may_store_raw is required"
const MAY_REDIST_TOKEN = "sources.may_redistribute is required"

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function licenseBody(overrides) {
  return {
    license: "NCL-terms",
    terms_url: "https://example.test/terms",
    may_store_raw: false,
    may_redistribute: true,
    attribution: "Norwegian Cruise Line",
    fetched_on: "2026-08-01",
    ...(overrides || {}),
  }
}

function hasToken(text, token) {
  return String(text || "").toLowerCase().includes(String(token).toLowerCase())
}

function asIds(val) {
  if (val == null || val === "") return []
  const list = Array.isArray(val) ? val : [val]
  return list
    .map((item) => (item && item.id ? String(item.id) : String(item || "")))
    .filter(Boolean)
}

describe("sources licensing fields", { skip: !hasPb }, () => {
  let admin
  let stamp

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
  })

  it("refuses a facts write whose source requires attribution and carries none (Then-cell 1)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-none-${stamp}`,
      url: "https://example.test/wiki",
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "",
        may_store_raw: true,
        may_redistribute: true,
      }),
    })
    await assert.rejects(
      () =>
        admin.collection("facts").create({
          subject_ref: "places/lic-none",
          key: "note",
          value: { text: "no attrib" },
          source: src.id,
          observed_on: "2026-08-01",
          confidence: 0.5,
          rule_version: "1.0.0",
        }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), ATTRIB_TOKEN)
    )
  })

  it("schema has the six licensing fields (Then-cell 2)", async () => {
    const col = await admin.collections.getOne("sources")
    const want = {
      license: "text",
      terms_url: "url",
      may_store_raw: "bool",
      may_redistribute: "bool",
      attribution: "text",
      fetched_on: "date",
    }
    for (const [name, type] of Object.entries(want)) {
      const field = fieldByName(col, name)
      assert.ok(field, name + " missing on sources")
      assert.equal(field.type, type, name + " type")
    }
  })

  it("stores a CC0 fact with empty attribution (expected)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-cc0-${stamp}`,
      ...licenseBody({ license: "CC0-1.0", attribution: "" }),
    })
    const fact = await admin.collection("facts").create({
      subject_ref: "places/lic-cc0",
      key: "note",
      value: { text: "cc0" },
      source: src.id,
      observed_on: "2026-08-01",
      confidence: 0.5,
      rule_version: "1.0.0",
    })
    assert.ok(fact.id)
    assert.deepEqual(asIds(fact.source), [src.id])
  })

  it("stores a CC-BY-SA fact when attribution is present (expected)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-by-${stamp}`,
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "Wikivoyage contributors",
      }),
    })
    const fact = await admin.collection("facts").create({
      subject_ref: "places/lic-by",
      key: "note",
      value: { text: "cited" },
      source: src.id,
      observed_on: "2026-08-01",
      confidence: 0.5,
      rule_version: "1.0.0",
    })
    assert.ok(fact.id)
  })

  it("stores a fact with no source (expected)", async () => {
    const fact = await admin.collection("facts").create({
      subject_ref: "places/lic-nosrc",
      key: "note",
      value: { text: "none" },
      rule_version: "1.0.0",
    })
    assert.ok(fact.id)
    assert.deepEqual(asIds(fact.source), [])
  })

  it("stores explicit false bools (expected)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-false-${stamp}`,
      ...licenseBody({
        license: "CC0-1.0",
        attribution: "",
        may_store_raw: false,
        may_redistribute: false,
      }),
    })
    const stored = await admin.collection("sources").getOne(src.id)
    assert.equal(stored.may_store_raw, false)
    assert.equal(stored.may_redistribute, false)
  })

  it("refuses a create that omits may_store_raw (error)", async () => {
    const body = licenseBody()
    delete body.may_store_raw
    await assert.rejects(
      () =>
        admin.collection("sources").create({
          name: `lic-omit-store-${stamp}`,
          ...body,
        }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), MAY_STORE_TOKEN)
    )
  })

  it("refuses a create that omits may_redistribute (error)", async () => {
    const body = licenseBody()
    delete body.may_redistribute
    await assert.rejects(
      () =>
        admin.collection("sources").create({
          name: `lic-omit-redist-${stamp}`,
          ...body,
        }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), MAY_REDIST_TOKEN)
    )
  })

  it("refuses a create that omits license (error)", async () => {
    const body = licenseBody()
    delete body.license
    await assert.rejects(
      () =>
        admin.collection("sources").create({
          name: `lic-omit-license-${stamp}`,
          ...body,
        }),
      (err) => errStatus(err) === 400
    )
  })

  it("refuses a dangling facts.source (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("facts").create({
          subject_ref: "places/lic-dangle",
          key: "note",
          value: { text: "dangle" },
          source: "xxxxxxxxxxxxxxxxxxxxx".slice(0, 15),
          rule_version: "1.0.0",
        }),
      (err) => errStatus(err) === 400
    )
  })

  it("stores a source without class (edge)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-noclass-${stamp}`,
      ...licenseBody({ license: "CC0-1.0", attribution: "" }),
    })
    assert.ok(src.id)
    assert.equal(src.class, "")
  })

  it("refuses a cited source update that clears attribution (error)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-cited-${stamp}`,
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "Wikivoyage contributors",
      }),
    })
    const fact = await admin.collection("facts").create({
      subject_ref: "places/lic-cited",
      key: "note",
      value: { text: "cited" },
      source: src.id,
      observed_on: "2026-08-01",
      confidence: 0.5,
      rule_version: "1.0.0",
    })
    await assert.rejects(
      () => admin.collection("sources").update(src.id, { attribution: "" }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), ATTRIB_TOKEN)
    )
    const stored = await admin.collection("facts").getOne(fact.id)
    assert.deepEqual(asIds(stored.source), [src.id])
  })

  it("lets an uncited source clear attribution (expected)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-uncited-${stamp}`,
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "Wikivoyage contributors",
      }),
    })
    const updated = await admin.collection("sources").update(src.id, {
      attribution: "",
    })
    assert.equal(updated.attribution, "")
  })

  it("lets a cited source take a name-only PATCH (expected)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-name-${stamp}`,
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "Wikivoyage contributors",
      }),
    })
    await admin.collection("facts").create({
      subject_ref: "places/lic-name",
      key: "note",
      value: { text: "cited" },
      source: src.id,
      observed_on: "2026-08-01",
      confidence: 0.5,
      rule_version: "1.0.0",
    })
    const updated = await admin.collection("sources").update(src.id, {
      name: `lic-name-patched-${stamp}`,
    })
    assert.equal(updated.name, `lic-name-patched-${stamp}`)
    assert.equal(updated.attribution, "Wikivoyage contributors")
  })

  it("lets a cited CC0 source clear attribution (expected)", async () => {
    const src = await admin.collection("sources").create({
      name: `lic-cc0-clear-${stamp}`,
      ...licenseBody({
        license: "CC0-1.0",
        attribution: "optional line",
      }),
    })
    await admin.collection("facts").create({
      subject_ref: "places/lic-cc0-clear",
      key: "note",
      value: { text: "cc0" },
      source: src.id,
      observed_on: "2026-08-01",
      confidence: 0.5,
      rule_version: "1.0.0",
    })
    const updated = await admin.collection("sources").update(src.id, {
      attribution: "",
    })
    assert.equal(updated.attribution, "")
  })

  it("refuses a two-cite fact when one source needs a line and has none (error)", async () => {
    const cc0 = await admin.collection("sources").create({
      name: `lic-mix-cc0-${stamp}`,
      ...licenseBody({ license: "CC0-1.0", attribution: "" }),
    })
    const needs = await admin.collection("sources").create({
      name: `lic-mix-need-${stamp}`,
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "",
        may_store_raw: true,
        may_redistribute: true,
      }),
    })
    await assert.rejects(
      () =>
        admin.collection("facts").create({
          subject_ref: "places/lic-mix",
          key: "note",
          value: { text: "mix" },
          source: [cc0.id, needs.id],
          rule_version: "1.0.0",
        }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), ATTRIB_TOKEN)
    )
  })

  it("refuses a cited multi-select source that clears attribution (error)", async () => {
    const keep = await admin.collection("sources").create({
      name: `lic-multi-keep-${stamp}`,
      ...licenseBody({ license: "CC0-1.0", attribution: "" }),
    })
    const cited = await admin.collection("sources").create({
      name: `lic-multi-need-${stamp}`,
      ...licenseBody({
        license: "CC-BY-SA-4.0",
        attribution: "Wikivoyage contributors",
      }),
    })
    await admin.collection("facts").create({
      subject_ref: "places/lic-multi",
      key: "note",
      value: { text: "cited" },
      source: [keep.id, cited.id],
      rule_version: "1.0.0",
    })
    await assert.rejects(
      () => admin.collection("sources").update(cited.id, { attribution: "" }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), ATTRIB_TOKEN)
    )
  })

  it("lets an unmapped T5 places write land (expected)", async () => {
    const place = await admin.collection("places").create({
      name: `lic-place-${stamp}`,
      country: "Testland",
      type: "port",
    })
    assert.ok(place.id)
  })
})
