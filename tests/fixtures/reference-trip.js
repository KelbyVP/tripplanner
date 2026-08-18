/**
 * Seed engine for the reference trip (product-spec.md §9.7).
 * Static tables: reference-trip-data.js
 * Brief 05: full 17-day calendar + occasion graph via timeline_lib.
 */

import PocketBase from "pocketbase"
import { PASSWORD, TINY_PNG, USERS, ESCAPE_PARTY_NATIONALITY, ITEM_DEFS, ISOLATION_ITEM_DEFS } from "./reference-trip-data.js"
import { itemBodies } from "../../tools/escape-packing.mjs"
import {
  buildEscapeOccasionDrafts,
  escapeDayBodies,
  ESCAPE_ACTIVITY_SPECS,
} from "../../tools/escape-timeline-drafts.mjs"

function formFile(name, buf, type = "image/png") {
  return new File([buf], name, { type })
}

/** Prefer date lookup over days[i] (Brief 05 Appendix B). */
function dayByDate(days, date) {
  const d = days.find((x) => String(x.date).slice(0, 10) === date)
  if (!d) throw new Error("missing day for date " + date)
  return d
}

async function createUser(pb, email, displayName) {
  return pb.collection("users").create({
    email,
    password: PASSWORD,
    passwordConfirm: PASSWORD,
    emailVisibility: true,
    display_name: displayName,
    verified: true,
  })
}

async function createScope(pb, body) {
  return pb.collection("scopes").create(body)
}

async function loadExistingReferenceTrip(pb, byKey) {
  const scopesList = await pb.collection("scopes").getFullList()
  const findScope = (label) => scopesList.find((s) => s.label === label)
  const scopeA = findScope("Trip — Escape 2026")
  const scopeB = findScope("Kelby & Jill")
  const scopeC = findScope("Clint & Dawnell")
  const scopeD = findScope("Kelby")
  const scopeE = findScope("Jill")
  if (!scopeA || !scopeB || !scopeC || !scopeD || !scopeE) return null
  const kelby = byKey.kelby
  const jill = byKey.jill
  const clint = byKey.clint
  const dawnell = byKey.dawnell
  const outsider = byKey.outsider
  if (!kelby || !jill || !clint || !dawnell || !outsider) return null

  const trips = await pb.collection("trips").getFullList()
  const trip = trips.find((t) => t.scope === scopeA.id)
  if (!trip) return null
  const tasks = await pb.collection("tasks").getFullList()
  const task0 = tasks.find((t) => t.title === "Confirm passport validity for Schengen")
  const expenses = await pb.collection("expenses").getFullList()
  const madeira = expenses.find((e) => e.note === "Madeira café")
  const travelers = await pb.collection("travelers").getFullList()
  const travKelby = travelers.find((t) => t.user === kelby.id)
  const travJill = travelers.find((t) => t.user === jill.id)
  const packing = await pb.collection("packing_plans").getFullList()
  const packKelby = packing.find(
    (p) => p.scope === scopeB.id && p.traveler === travKelby?.id
  )
  const packJill = packing.find(
    (p) => p.scope === scopeB.id && p.traveler === travJill?.id
  )
  const artworks = await pb.collection("artworks").getFullList()
  const artHalifax = artworks.find(
    (a) => a.role === "postcard" && a.scope === scopeA.id
  )
  const artGib = artworks.find((a) => a.id !== artHalifax?.id && a.role === "postcard")
  const memories = await pb.collection("memories").getFullList()
  const memJillPrivate = memories.find(
    (m) => m.caption === "Jill private Azores photo — unpromoted"
  )
  const memKelbyPrivate = memories.find((m) => m.caption === "Kelby Gibraltar rock")
  const memBPhoto = memories.find((m) => m.caption === "Madeira couple photo")
  const items = await pb.collection("items").getFullList()
  const itemK1 = items.find((r) => r.name === "Navy blazer")
  const itemJ1 = items.find((r) => r.name === "Black evening dress")
  const itemC1 = items.find((r) => r.name === "Clint polo")
  const devices = await pb.collection("devices").getFullList()
  const devKelby = devices.find((d) => d.label === "Kelby Pixel")
  const devJill = devices.find((d) => d.label === "Jill Pixel")
  const places = await pb.collection("places").getFullList()
  const placeGib = places.find((p) => p.name === "Gibraltar Rock")
  const placePd = places.find((p) => p.name === "Ponta Delgada Marina")
  const days = await pb.collection("days").getFullList()
  const segments = await pb.collection("segments").getFullList()
  const occasions = await pb.collection("occasions").getFullList()
  if (
    !task0 ||
    !madeira ||
    !packKelby ||
    !packJill ||
    !artHalifax ||
    !memJillPrivate ||
    !memKelbyPrivate ||
    !itemC1
  ) {
    return null
  }
  const packingPlans = { kelby: packKelby.id, jill: packJill.id }
  return {
    password: PASSWORD,
    users: {
      kelby: { id: kelby.id, email: kelby.email, display: "Kelby" },
      jill: { id: jill.id, email: jill.email, display: "Jill" },
      clint: { id: clint.id, email: clint.email, display: "Clint" },
      dawnell: { id: dawnell.id, email: dawnell.email, display: "Dawnell" },
      outsider: { id: outsider.id, email: outsider.email, display: "Outsider" },
    },
    scopes: {
      A: scopeA.id,
      B: scopeB.id,
      C: scopeC.id,
      D: scopeD.id,
      E: scopeE.id,
    },
    trip: trip.id,
    days: days.map((d) => d.id),
    segments: {
      sail: (segments.find((s) => s.kind === "sail") || {}).id,
      flight: (segments.find((s) => s.kind === "flight") || {}).id,
    },
    memories: {
      jillPrivate: memJillPrivate.id,
      kelbyPrivate: memKelbyPrivate.id,
      couplePhoto: memBPhoto ? memBPhoto.id : memKelbyPrivate.id,
    },
    mustSee: {
      kelby: [
        { collection: "tasks", id: task0.id },
        { collection: "trips", id: trip.id },
        { collection: "packing_plans", id: packingPlans.kelby },
        { collection: "artworks", id: artHalifax.id },
      ],
      jill: [
        { collection: "tasks", id: task0.id },
        { collection: "expenses", id: madeira.id },
        { collection: "packing_plans", id: packingPlans.jill },
        { collection: "artworks", id: artHalifax.id },
      ],
      clint: [
        { collection: "tasks", id: task0.id },
        { collection: "items", id: itemC1.id },
        { collection: "artworks", id: artHalifax.id },
      ],
      dawnell: [
        { collection: "tasks", id: task0.id },
        { collection: "items", id: itemC1.id },
        { collection: "artworks", id: artHalifax.id },
      ],
    },
    items: {
      j1: itemJ1 ? itemJ1.id : itemC1.id,
      k1: itemK1 ? itemK1.id : itemC1.id,
      c1: itemC1.id,
    },
    packingPlans,
    artworks: {
      halifax: artHalifax.id,
      gibraltar: artGib ? artGib.id : artHalifax.id,
    },
    devices: {
      kelby: devKelby ? devKelby.id : "",
      jill: devJill ? devJill.id : "",
    },
    placeGib: placeGib ? placeGib.id : "",
    placePd: placePd ? placePd.id : "",
    occasionCount: occasions.length,
  }
}

/** Create many rows: { collection, rows: object[] } */
async function bulk(pb, collection, rows) {
  const out = []
  for (const row of rows) {
    out.push(await pb.collection(collection).create(row))
  }
  return out
}

/**
 * @param {string} baseUrl
 * @param {{ email: string, password: string }} admin
 */
export async function seedReferenceTrip(baseUrl, admin) {
  const pb = new PocketBase(baseUrl)
  pb.autoCancellation(false)
  await pb.collection("_superusers").authWithPassword(admin.email, admin.password)

  const byKey = {}
  for (const u of USERS) {
    try {
      byKey[u.key] = await pb
        .collection("users")
        .getFirstListItem('email="' + u.email + '"')
    } catch {
      byKey[u.key] = await createUser(pb, u.email, u.display)
    }
  }
  const existing = await loadExistingReferenceTrip(pb, byKey)
  if (existing) return existing
  const kelby = byKey.kelby
  const jill = byKey.jill
  const clint = byKey.clint
  const dawnell = byKey.dawnell
  const outsider = byKey.outsider

  const allFour = [kelby.id, jill.id, clint.id, dawnell.id]
  const coupleKJ = [kelby.id, jill.id]
  const coupleCD = [clint.id, dawnell.id]

  const scopeA = await createScope(pb, {
    label: "Trip — Escape 2026",
    members: allFour,
    editors: allFour,
    owners: [kelby.id],
    enabled_modules: ["timeline", "budget", "ports", "journal"],
  })

  const trip = await pb.collection("trips").create({
    scope: scopeA.id,
    created_by: kelby.id,
    type: "cruise",
    name: "Norwegian Escape — New York to Barcelona",
    start: "2026-09-26",
    end: "2026-10-12",
    reservation: "65851725",
    ship: "Norwegian Escape",
  })
  await pb.collection("scopes").update(scopeA.id, {
    trip: trip.id,
    members: allFour,
    editors: allFour,
    owners: [kelby.id],
  })

  const scopeB = await createScope(pb, {
    label: "Kelby & Jill",
    trip: trip.id,
    members: coupleKJ,
    editors: coupleKJ,
    owners: [kelby.id],
    enabled_modules: ["wardrobe", "private", "journal", "budget"],
  })
  const scopeC = await createScope(pb, {
    label: "Clint & Dawnell",
    trip: trip.id,
    members: coupleCD,
    editors: coupleCD,
    owners: [clint.id],
    enabled_modules: ["wardrobe", "journal"],
  })
  const scopeD = await createScope(pb, {
    label: "Kelby",
    trip: trip.id,
    members: [kelby.id],
    editors: [kelby.id],
    owners: [kelby.id],
    enabled_modules: ["documents", "medication"],
  })
  const scopeE = await createScope(pb, {
    label: "Jill",
    trip: trip.id,
    members: [jill.id],
    editors: [jill.id],
    owners: [jill.id],
    enabled_modules: ["documents", "medication"],
  })

  const scopes = { A: scopeA, B: scopeB, C: scopeC, D: scopeD, E: scopeE }
  const by = (userId) => userId
  const sc = (letter) => scopes[letter].id

  const [segSail, segFlight] = await bulk(pb, "segments", [
    {
      scope: sc("A"),
      created_by: by(kelby.id),
      trip: trip.id,
      kind: "sail",
      start: "2026-09-26",
      end: "2026-10-12",
      operator: "Norwegian Cruise Line",
    },
    {
      scope: sc("A"),
      created_by: by(kelby.id),
      trip: trip.id,
      kind: "flight",
      start: "2026-10-12",
      end: "2026-10-13",
      operator: "TBD homebound",
    },
  ])

  const days = await bulk(
    pb,
    "days",
    escapeDayBodies({
      scopeId: sc("A"),
      createdBy: kelby.id,
      tripId: trip.id,
    })
  )

  // T5 places: unscoped (no scope / created_by fields). Admin/seed only.
  const places = await bulk(pb, "places", [
    { name: "New York Port", country: "USA", type: "port" },
    { name: "Halifax waterfront", country: "Canada", type: "port" },
    { name: "Sydney NS pier", country: "Canada", type: "port" },
    {
      name: "Ponta Delgada Marina",
      country: "Portugal",
      type: "port",
      coords: { lat: 37.7394, lon: -25.6687 },
    },
    { name: "Funchal", country: "Portugal", type: "city" },
    {
      name: "Gibraltar Rock",
      country: "UK territory",
      type: "attraction",
      coords: { lat: 36.1408, lon: -5.3536 },
    },
    { name: "Motril", country: "Spain", type: "port" },
    { name: "Melilla", country: "Spain", type: "port" },
    { name: "Ibiza", country: "Spain", type: "port" },
    { name: "Palma de Mallorca", country: "Spain", type: "port" },
    { name: "Barcelona", country: "Spain", type: "port" },
  ])
  const placeByName = Object.fromEntries(places.map((p) => [p.name, p]))

  // Brief 05: shared Escape drafts (same graph as production seed).
  const dayPlain = days.map((d) => ({
    date: String(d.date).slice(0, 10),
    kind: d.kind,
  }))
  const occasionDrafts = buildEscapeOccasionDrafts(dayPlain)
  const occasionRows = []
  /** date|template_id → will fill after create */
  const occTemplateKeys = []
  for (const draft of occasionDrafts) {
    const day = dayByDate(days, draft.date)
    occasionRows.push({
      scope: sc("A"),
      created_by: kelby.id,
      day: day.id,
      kind: draft.kind,
      label: draft.label,
      start: draft.start,
      end: draft.end,
      dress_code: draft.dress_code,
      exposure: draft.exposure,
      activity_level: draft.activity_level,
    })
    occTemplateKeys.push(draft.date + "|" + draft.template_id)
  }
  const allOccasions = await bulk(pb, "occasions", occasionRows)
  const occByTemplate = {}
  for (let i = 0; i < allOccasions.length; i++) {
    occByTemplate[occTemplateKeys[i]] = allOccasions[i]
  }

  const activityRows = []
  for (const spec of ESCAPE_ACTIVITY_SPECS) {
    const occ = occByTemplate[spec.date + "|" + spec.template_id]
    if (!occ) {
      throw new Error(
        "missing occasion for activity " + spec.date + " " + spec.template_id
      )
    }
    const row = {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occ.id,
      name: spec.name,
      cost: spec.cost,
      cash_required: !!spec.cash_required,
      status: spec.status || "planned",
    }
    if (spec.booking_ref) row.booking_ref = spec.booking_ref
    if (spec.placeName && placeByName[spec.placeName]) {
      row.place = placeByName[spec.placeName].id
    }
    activityRows.push(row)
  }
  await bulk(pb, "activities", activityRows)

  // Outfits hang off shared occasions (Scope B private after PARENT_OF fix).
  const occDinner = occByTemplate["2026-10-04|port.dinner"]
  const occShow = occByTemplate["2026-10-01|sea.show"]
  if (!occDinner || !occShow) {
    throw new Error("missing dinner/show occasions for outfit seed")
  }

  const [travKelby, travJill, travClint, travDawnell] = await bulk(pb, "travelers", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      user: kelby.id,
      nationality: ESCAPE_PARTY_NATIONALITY,
      sizes: { shirt: "L", shoe: 11 },
      dietary: { notes: "none" },
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      user: jill.id,
      nationality: ESCAPE_PARTY_NATIONALITY,
      sizes: { dress: 8, shoe: 7 },
      dietary: { notes: "none" },
    },
    { scope: sc("C"), created_by: clint.id, user: clint.id, sizes: { shirt: "XL" } },
    { scope: sc("C"), created_by: clint.id, user: dawnell.id, sizes: { dress: 10 } },
  ])

  await bulk(pb, "documents", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      traveler: travKelby.id,
      kind: "passport",
      label: "Kelby US passport",
      expires_on: "2032-04-15",
      issued_on: "2022-04-15",
      issuing_country: "US",
      remediation_days: 42,
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      traveler: travJill.id,
      kind: "passport",
      label: "Jill US passport",
      expires_on: "2031-11-02",
      issued_on: "2021-11-02",
      issuing_country: "US",
      remediation_days: 42,
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      kind: "insurance",
      label: "Couple travel insurance",
      expires_on: "2026-10-20",
    },
  ])

  await bulk(pb, "med_plans", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      traveler: travKelby.id,
      drug: "Atorvastatin",
      form: "tablet",
      schedule: { time: "21:00", ship: true },
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      traveler: travJill.id,
      drug: "Vitamin D",
      form: "capsule",
      schedule: { time: "08:00", ship: true },
    },
  ])

  const tasks = await bulk(pb, "tasks", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      title: "Confirm passport validity for Schengen",
      due_rule: "depart - 42d",
      lead_days: 42,
      state: "due",
      status: "open",
      module: "documents",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      title: "Book Barcelona homebound flight",
      due_rule: "depart - 21d",
      lead_days: 21,
      state: "due",
      status: "open",
      module: "timeline",
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      title: "Pack formal night outfits",
      state: "due",
      status: "open",
      module: "wardrobe",
    },
  ])

  await bulk(pb, "expenses", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      trip: trip.id,
      day: dayByDate(days, "2026-09-26").id,
      amount: 120,
      currency: "USD",
      payer: kelby.id,
      split_rule: "equal4",
      note: "Embark taxi share",
    },
    {
      scope: sc("B"),
      created_by: jill.id,
      trip: trip.id,
      amount: 45,
      currency: "EUR",
      payer: jill.id,
      split_rule: "couple",
      note: "Madeira café",
    },
    {
      scope: sc("C"),
      created_by: clint.id,
      trip: trip.id,
      amount: 30,
      currency: "EUR",
      payer: clint.id,
      note: "Ibiza gelato",
    },
  ])

  // Brief 04: Escape production cash plans on Scope B only (couple privacy).
  // Amounts are seed placeholders; ops seed rebuilds from cash_defaults pack.
  await bulk(pb, "cash_plans", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      country: "Canada",
      currency: "CAD",
      amount: 200,
      party_size: 2,
      denominations: { "20": 10 },
      reasons: ["tips", "taxi"],
      pack_version: "2026.08.1",
      status: "draft",
      user_edited: false,
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      country: "Portugal",
      currency: "EUR",
      amount: 194,
      party_size: 2,
      denominations: { "20": 9, "10": 1, "5": 0 },
      reasons: ["shore cash"],
      pack_version: "2026.08.1",
      status: "draft",
      user_edited: false,
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      country: "UK territory",
      currency: "GBP",
      amount: 85,
      party_size: 2,
      denominations: { "20": 4, "5": 1 },
      reasons: ["taxi"],
      pack_version: "2026.08.1",
      status: "draft",
      user_edited: false,
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      country: "Spain",
      currency: "EUR",
      amount: 385,
      party_size: 2,
      reasons: ["personal buffer", "ports"],
      pack_version: "2026.08.1",
      status: "draft",
      user_edited: false,
    },
  ])

  const itemRows = []
    .concat(
      itemBodies(ITEM_DEFS.kelby, {
        scopeId: sc("B"),
        createdBy: kelby.id,
        travelerId: travKelby.id,
      })
    )
    .concat(
      itemBodies(ITEM_DEFS.jill, {
        scopeId: sc("B"),
        createdBy: jill.id,
        travelerId: travJill.id,
      })
    )
    .concat(
      ISOLATION_ITEM_DEFS.map((d) => ({
        scope: sc("C"),
        created_by: clint.id,
        traveler: d.owner === "clint" ? travClint.id : travDawnell.id,
        category: d.category,
        name: d.name,
        attributes: {},
        state: d.state || "owned",
      }))
    )
  const seededItems = await bulk(pb, "items", itemRows)
  const itemK1 = seededItems.find((r) => r.name === "Navy blazer")
  const itemJ1 = seededItems.find((r) => r.name === "Black evening dress")
  const itemC1 = seededItems.find((r) => r.name === "Clint polo")
  if (!itemK1 || !itemJ1 || !itemC1) {
    throw new Error("missing named wardrobe items for outfits/isolation")
  }

  // Isolation packing plans are draft rows. Full Escape recommend stays in packing seed.
  const [planKelby, planJill] = await bulk(pb, "packing_plans", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      traveler: travKelby.id,
      status: "draft",
      lines: [],
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      traveler: travJill.id,
      status: "draft",
      lines: [],
    },
  ])
  const packingPlans = { kelby: planKelby.id, jill: planJill.id }

  await bulk(pb, "outfits", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      occasion: occDinner.id,
      traveler: travJill.id,
      items: [itemJ1.id],
      score: 0.9,
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      occasion: occShow.id,
      traveler: travKelby.id,
      items: [itemK1.id],
      score: 0.8,
    },
  ])

  const [pack] = await bulk(pb, "attribute_packs", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      name: "Neckline plan",
      rules: { version: 1, note: "private module pack" },
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      name: "Formal nights",
      rules: { nights: 4 },
    },
  ])

  await bulk(pb, "quota_targets", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      pack: pack.id,
      key: "v_neck_min",
      target: {
        unit: "count",
        comparator: "gte",
        subset: {},
        group_by: null,
        bound: 3,
      },
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      pack: pack.id,
      key: "strapless_max",
      target: {
        unit: "count",
        comparator: "lte",
        subset: {},
        group_by: null,
        bound: 1,
      },
    },
  ])

  const [devKelby, devJill] = await bulk(pb, "devices", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      user: kelby.id,
      label: "Kelby Pixel",
      platform: "android",
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      user: jill.id,
      label: "Jill Pixel",
      platform: "android",
    },
    {
      scope: sc("C"),
      created_by: clint.id,
      user: clint.id,
      label: "Clint phone",
      platform: "android",
    },
  ])

  const [memJillPrivate, memKelbyPrivate, memBNote, memCNote, memBPhoto, memANote] =
    await bulk(pb, "memories", [
      {
        scope: sc("E"),
        created_by: jill.id,
        day: dayByDate(days, "2026-10-04").id,
        kind: "photo",
        media: formFile("jill-azores.png", TINY_PNG),
        captured_at: "2026-10-04T11:22:00",
        device: devJill.id,
        ship_time: "2026-10-04T11:22:00",
        caption: "Jill private Azores photo — unpromoted",
      },
      {
        scope: sc("D"),
        created_by: kelby.id,
        day: dayByDate(days, "2026-10-07").id,
        kind: "photo",
        media: formFile("kelby-gib.png", TINY_PNG),
        captured_at: "2026-10-07T10:00:00",
        device: devKelby.id,
        caption: "Kelby Gibraltar rock",
      },
      {
        scope: sc("B"),
        created_by: kelby.id,
        day: dayByDate(days, "2026-09-26").id,
        kind: "note",
        caption: "Embark day note for couple",
      },
      {
        scope: sc("C"),
        created_by: clint.id,
        day: dayByDate(days, "2026-10-10").id,
        kind: "note",
        caption: "Clint Ibiza note",
      },
      {
        scope: sc("B"),
        created_by: jill.id,
        day: dayByDate(days, "2026-10-06").id,
        kind: "photo",
        media: formFile("madeira-share.png", TINY_PNG),
        caption: "Madeira couple photo",
      },
      {
        scope: sc("A"),
        created_by: kelby.id,
        day: dayByDate(days, "2026-09-26").id,
        kind: "note",
        caption: "Trip-wide embark note",
      },
    ])

  const [albumB, albumA] = await bulk(pb, "albums", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      audience_label: "Kelby & Jill — family",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      audience_label: "Trip group album",
    },
  ])

  // album_media must share scope with its memory (hook-enforced).
  await bulk(pb, "album_media", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      album: albumB.id,
      memory: memBPhoto.id,
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      album: albumA.id,
      memory: memANote.id,
    },
  ])

  await bulk(pb, "share_proposals", [
    {
      scope: sc("E"),
      created_by: jill.id,
      memory: memJillPrivate.id,
      target_scope: sc("B"),
      status: "pending",
    },
    {
      scope: sc("D"),
      created_by: kelby.id,
      memory: memKelbyPrivate.id,
      target_scope: sc("A"),
      status: "pending",
    },
  ])

  await bulk(pb, "conflicts", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      entity_ref: `days/${dayByDate(days, "2026-10-08").id}`,
      field: "port_name",
      versions: [
        { by: kelby.id, value: "Motril" },
        { by: clint.id, value: "Motril Marina" },
      ],
      participants: [kelby.id, clint.id],
      resolution: "",
    },
    {
      scope: sc("B"),
      created_by: jill.id,
      entity_ref: "outfits/pending",
      field: "items",
      versions: [{ by: jill.id, value: [itemJ1.id] }],
      participants: [jill.id, kelby.id],
    },
  ])

  await bulk(pb, "device_clocks", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      device: devKelby.id,
      segment: segSail.id,
      detected_offset: -240,
      confidence: 0.7,
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      device: devJill.id,
      segment: segSail.id,
      detected_offset: -240,
      confidence: 0.6,
    },
  ])

  // T5 sources/facts: unscoped.
  const [srcNcl, srcEes] = await bulk(pb, "sources", [
    {
      name: "NCL Escape deck plans",
      url: "https://www.ncl.com/",
      class: "vendor",
      license: "NCL-terms",
      terms_url: "https://www.ncl.com/",
      may_store_raw: false,
      may_redistribute: true,
      attribution: "Norwegian Cruise Line",
      fetched_on: "2026-08-01",
    },
    {
      name: "EU EES official",
      class: "official",
      license: "NCL-terms",
      terms_url: "https://example.test/terms",
      may_store_raw: false,
      may_redistribute: true,
      attribution: "European Commission",
      fetched_on: "2026-08-01",
    },
  ])

  await bulk(pb, "facts", [
    {
      subject_ref: "place/gibraltar",
      key: "currency",
      value: { primary: "GBP", also: "EUR" },
      source: srcNcl.id,
      observed_on: "2026-08-01",
      confidence: 0.95,
      rule_version: "1.0.0",
    },
    {
      subject_ref: "entry/schengen",
      key: "ees_operational",
      value: { since: "2026-04" },
      source: srcEes.id,
      observed_on: "2026-08-01",
      confidence: 0.9,
      rule_version: "1.0.0",
    },
  ])

  await bulk(pb, "sync_log", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      device: devKelby.id,
      status: "ok",
      detail: "initial seed sync",
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      device: devJill.id,
      status: "ok",
      detail: "initial seed sync",
    },
  ])

  const halifax = dayByDate(days, "2026-09-28")
  const gibraltar = dayByDate(days, "2026-10-07")
  const seedArtwork = async (label, body) => {
    try {
      return await pb.collection("artworks").create(body)
    } catch (err) {
      const data = err && err.response && err.response.data
      const unique =
        data &&
        data.subject_key &&
        data.subject_key.code === "validation_not_unique"
      if (!unique) {
        throw new Error(
          "artwork seed " + label + ": " + JSON.stringify(err && err.response)
        )
      }
      const rows = await pb.collection("artworks").getFullList({
        filter: `subject_id = "${body.subject_id}" && role = "${body.role}"`,
      })
      if (!rows.length) {
        throw new Error("artwork seed " + label + ": unique miss and no row")
      }
      return rows[0]
    }
  }
  const artHalifax = await seedArtwork("halifax", {
    scope: sc("A"),
    created_by: kelby.id,
    subject_collection: "days",
    subject_id: halifax.id,
    role: "postcard",
  })
  const artGib = await seedArtwork("gibraltar", {
    scope: sc("A"),
    created_by: kelby.id,
    subject_collection: "days",
    subject_id: gibraltar.id,
    role: "postcard",
  })

  // Refresh peers after all membership is final.
  for (const s of Object.values(scopes)) {
    const fresh = await pb.collection("scopes").getOne(s.id)
    await pb.collection("scopes").update(s.id, {
      members: fresh.members,
      editors: fresh.editors,
      owners: fresh.owners,
    })
  }

  return {
    password: PASSWORD,
    users: {
      kelby: { id: kelby.id, email: kelby.email, display: "Kelby" },
      jill: { id: jill.id, email: jill.email, display: "Jill" },
      clint: { id: clint.id, email: clint.email, display: "Clint" },
      dawnell: { id: dawnell.id, email: dawnell.email, display: "Dawnell" },
      outsider: { id: outsider.id, email: outsider.email, display: "Outsider" },
    },
    scopes: {
      A: scopeA.id,
      B: scopeB.id,
      C: scopeC.id,
      D: scopeD.id,
      E: scopeE.id,
    },
    trip: trip.id,
    days: days.map((d) => d.id),
    segments: { sail: segSail.id, flight: segFlight.id },
    memories: {
      jillPrivate: memJillPrivate.id,
      kelbyPrivate: memKelbyPrivate.id,
      couplePhoto: memBPhoto.id,
    },
    /** Positive-control rows each user must see (collection, id). */
    mustSee: {
      kelby: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "trips", id: trip.id },
        { collection: "packing_plans", id: packingPlans.kelby },
        { collection: "artworks", id: artHalifax.id },
      ],
      jill: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "expenses", id: (await pb.collection("expenses").getFullList()).find((e) => e.note === "Madeira café").id },
        { collection: "packing_plans", id: packingPlans.jill },
        { collection: "artworks", id: artHalifax.id },
      ],
      clint: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "items", id: itemC1.id },
        { collection: "artworks", id: artHalifax.id },
      ],
      dawnell: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "items", id: itemC1.id },
        { collection: "artworks", id: artHalifax.id },
      ],
    },
    attributePack: pack.id,
    items: { j1: itemJ1.id, k1: itemK1.id, c1: itemC1.id },
    packingPlans,
    artworks: { halifax: artHalifax.id, gibraltar: artGib.id },
    devices: { kelby: devKelby.id, jill: devJill.id },
    placeGib: placeByName["Gibraltar Rock"].id,
    placePd: placeByName["Ponta Delgada Marina"].id,
    occasionCount: allOccasions.length,
  }
}
