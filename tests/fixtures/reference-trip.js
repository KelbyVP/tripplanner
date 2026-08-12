/**
 * Seed engine for the reference trip (product-spec.md §9.7).
 * Static tables: reference-trip-data.js
 * Brief 05: full 17-day calendar + occasion graph via timeline_lib.
 */

import PocketBase from "pocketbase"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { PASSWORD, TINY_PNG, DAY_DEFS, USERS, ESCAPE_PARTY_NATIONALITY } from "./reference-trip-data.js"

const require = createRequire(import.meta.url)
const timeline = require(
  join(dirname(fileURLToPath(import.meta.url)), "../../pb/pb_hooks/timeline_lib.js")
)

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
    byKey[u.key] = await createUser(pb, u.email, u.display)
  }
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
    DAY_DEFS.map((d) => ({
      scope: sc("A"),
      created_by: kelby.id,
      trip: trip.id,
      ship_time_offset_min: 0,
      ...d,
    }))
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

  // Brief 05: materialize occasion templates for every day (Scope A).
  const occasionRows = []
  for (const day of days) {
    const drafts = timeline.materializeOccasionsForDay({
      date: String(day.date).slice(0, 10),
      kind: day.kind,
    })
    for (const draft of drafts) {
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
    }
  }
  const allOccasions = await bulk(pb, "occasions", occasionRows)

  function findOcc(dayDate, kind, labelContains) {
    const day = dayByDate(days, dayDate)
    return allOccasions.find(
      (o) =>
        o.day === day.id &&
        o.kind === kind &&
        (!labelContains || String(o.label || "").includes(labelContains))
    )
  }

  const occPdExcursion = findOcc("2026-10-04", "excursion")
  const occPdDinner = findOcc("2026-10-04", "dinner")
  const occPdLunch = findOcc("2026-10-04", "lunch")
  const occSeaShow = findOcc("2026-10-01", "show")
  const occGibTransit = findOcc("2026-10-07", "transit", "Return")
  const occGibTaxi = findOcc("2026-10-07", "transit", "Ashore")
  const occIbizaLunch = findOcc("2026-10-10", "lunch")

  await bulk(pb, "activities", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occPdExcursion.id,
      place: placeByName["Ponta Delgada Marina"].id,
      name: "NCL or independent Azores",
      cost: 89,
      booking_ref: "NCL-AZORES-01",
      cash_required: false,
      status: "booked",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occPdLunch.id,
      name: "Café / market",
      cost: 25,
      cash_required: true,
      status: "planned",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occPdDinner.id,
      name: "Dinner onboard",
      cost: 0,
      status: "planned",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occGibTaxi.id,
      place: placeByName["Gibraltar Rock"].id,
      name: "Taxi / cable cash buffer",
      cost: 30,
      cash_required: true,
      status: "planned",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occIbizaLunch.id,
      name: "Shore cash buffer",
      cost: 40,
      cash_required: true,
      status: "planned",
    },
  ])

  // Aliases used by outfit / memory seed below
  const occDinner = occPdDinner
  const occShow = occSeaShow
  void occGibTransit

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
      status: "open",
      module: "documents",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      title: "Book Barcelona homebound flight",
      due_rule: "depart - 21d",
      lead_days: 21,
      status: "open",
      module: "timeline",
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      title: "Pack formal night outfits",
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

  const [itemK1, itemJ1, itemC1] = await bulk(pb, "items", [
    {
      scope: sc("B"),
      created_by: kelby.id,
      traveler: travKelby.id,
      category: "shirt",
      name: "Navy blazer shirt",
      attributes: { color: "navy", formal: true },
      state: "owned",
    },
    {
      scope: sc("B"),
      created_by: jill.id,
      traveler: travJill.id,
      category: "dress",
      name: "Black evening dress",
      attributes: { color: "black", formal: true },
      state: "owned",
    },
    {
      scope: sc("C"),
      created_by: clint.id,
      traveler: travClint.id,
      category: "shirt",
      name: "Clint polo",
      state: "owned",
    },
    {
      scope: sc("C"),
      created_by: clint.id,
      traveler: travDawnell.id,
      category: "dress",
      name: "Dawnell sundress",
      state: "owned",
    },
  ])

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
    { scope: sc("B"), created_by: kelby.id, pack: pack.id, key: "v_neck_min", target: 3 },
    { scope: sc("B"), created_by: kelby.id, pack: pack.id, key: "strapless_max", target: 1 },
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
    },
    {
      name: "EU EES official",
      class: "official",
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
    },
    {
      subject_ref: "entry/schengen",
      key: "ees_operational",
      value: { since: "2026-04" },
      source: srcEes.id,
      observed_on: "2026-08-01",
      confidence: 0.9,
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
      ],
      jill: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "expenses", id: (await pb.collection("expenses").getFullList()).find((e) => e.note === "Madeira café").id },
      ],
      clint: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "items", id: itemC1.id },
      ],
      dawnell: [
        { collection: "tasks", id: tasks[0].id },
        { collection: "items", id: itemC1.id },
      ],
    },
    attributePack: pack.id,
    items: { j1: itemJ1.id, k1: itemK1.id, c1: itemC1.id },
    devices: { kelby: devKelby.id, jill: devJill.id },
    placeGib: placeByName["Gibraltar Rock"].id,
    placePd: placeByName["Ponta Delgada Marina"].id,
    occasionCount: allOccasions.length,
  }
}
