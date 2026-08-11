/**
 * Seed the reference trip (product-spec.md §9.7 / HANDOFF scopes).
 *
 * Four users, five scopes, ≥2 rows per collection per relevant scope.
 * Uses superuser auth so T5 and membership setup are unrestricted.
 *
 * Returns { users, scopes, trip, days, ...ids } for the isolation suite.
 */

import PocketBase from "pocketbase"

const PASSWORD = "TestPass-Escape-2026!"

/** Tiny 1×1 PNG for memory/document file assertions. */
const TINY_PNG = Buffer.from(
  "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==",
  "base64"
)

function formFile(name, buf, type = "image/png") {
  return new File([buf], name, { type })
}

async function createUser(pb, email, displayName) {
  // Superuser create on auth collection.
  const rec = await pb.collection("users").create({
    email,
    password: PASSWORD,
    passwordConfirm: PASSWORD,
    emailVisibility: true,
    display_name: displayName,
    verified: true,
  })
  return rec
}

async function createScope(pb, { label, trip, members, editors, owners, modules }) {
  const body = {
    label,
    enabled_modules: modules || [],
    members,
    editors,
    owners,
  }
  if (trip) body.trip = trip
  return pb.collection("scopes").create(body)
}

/**
 * @param {string} baseUrl e.g. http://127.0.0.1:18091
 * @param {{ email: string, password: string }} admin
 */
export async function seedReferenceTrip(baseUrl, admin) {
  const pb = new PocketBase(baseUrl)
  pb.autoCancellation(false)
  await pb.collection("_superusers").authWithPassword(admin.email, admin.password)

  // --- users ---
  const kelby = await createUser(pb, "kelby@tripplanner.test", "Kelby")
  const jill = await createUser(pb, "jill@tripplanner.test", "Jill")
  const clint = await createUser(pb, "clint@tripplanner.test", "Clint")
  const dawnell = await createUser(pb, "dawnell@tripplanner.test", "Dawnell")
  // Lonely user with zero scopes (assertion 13).
  const outsider = await createUser(pb, "outsider@tripplanner.test", "Outsider")

  const allFour = [kelby.id, jill.id, clint.id, dawnell.id]
  const coupleKJ = [kelby.id, jill.id]
  const coupleCD = [clint.id, dawnell.id]

  // --- trip (Scope A first without trip, then trip, then link) ---
  // Create Scope A without trip relation first.
  const scopeA = await createScope(pb, {
    label: "Trip — Escape 2026",
    members: allFour,
    editors: allFour,
    owners: [kelby.id],
    modules: ["timeline", "budget", "ports", "journal"],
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

  await pb.collection("scopes").update(scopeA.id, { trip: trip.id })

  const scopeB = await createScope(pb, {
    label: "Kelby & Jill",
    trip: trip.id,
    members: coupleKJ,
    editors: coupleKJ,
    owners: [kelby.id],
    modules: ["wardrobe", "private", "journal"],
  })
  const scopeC = await createScope(pb, {
    label: "Clint & Dawnell",
    trip: trip.id,
    members: coupleCD,
    editors: coupleCD,
    owners: [clint.id],
    modules: ["wardrobe", "journal"],
  })
  const scopeD = await createScope(pb, {
    label: "Kelby",
    trip: trip.id,
    members: [kelby.id],
    editors: [kelby.id],
    owners: [kelby.id],
    modules: ["documents", "medication"],
  })
  const scopeE = await createScope(pb, {
    label: "Jill",
    trip: trip.id,
    members: [jill.id],
    editors: [jill.id],
    owners: [jill.id],
    modules: ["documents", "medication"],
  })

  const scopes = { A: scopeA, B: scopeB, C: scopeC, D: scopeD, E: scopeE }

  // --- segments (Scope A) ---
  const segSail = await pb.collection("segments").create({
    scope: scopeA.id,
    created_by: kelby.id,
    trip: trip.id,
    kind: "sail",
    start: "2026-09-26",
    end: "2026-10-12",
    operator: "Norwegian Cruise Line",
  })
  const segFlight = await pb.collection("segments").create({
    scope: scopeA.id,
    created_by: kelby.id,
    trip: trip.id,
    kind: "flight",
    start: "2026-10-12",
    end: "2026-10-13",
    operator: "TBD homebound",
  })

  // --- days (ports from §9.7) ---
  const dayDefs = [
    { date: "2026-09-26", kind: "embark", port_name: "New York", country: "USA", currency: "USD" },
    { date: "2026-09-28", kind: "port", port_name: "Halifax", country: "Canada", currency: "CAD" },
    { date: "2026-09-29", kind: "port", port_name: "Sydney NS", country: "Canada", currency: "CAD" },
    { date: "2026-10-01", kind: "sea", port_name: "Atlantic crossing", country: "", currency: "" },
    { date: "2026-10-04", kind: "port", port_name: "Ponta Delgada", country: "Portugal", currency: "EUR" },
    { date: "2026-10-06", kind: "port", port_name: "Madeira", country: "Portugal", currency: "EUR" },
    { date: "2026-10-07", kind: "port", port_name: "Gibraltar", country: "UK territory", currency: "GBP" },
    { date: "2026-10-08", kind: "port", port_name: "Motril", country: "Spain", currency: "EUR" },
    { date: "2026-10-09", kind: "port", port_name: "Melilla", country: "Spain", currency: "EUR" },
    { date: "2026-10-10", kind: "port", port_name: "Ibiza", country: "Spain", currency: "EUR" },
    { date: "2026-10-11", kind: "port", port_name: "Palma de Mallorca", country: "Spain", currency: "EUR" },
    { date: "2026-10-12", kind: "disembark", port_name: "Barcelona", country: "Spain", currency: "EUR" },
  ]
  const days = []
  for (const d of dayDefs) {
    days.push(
      await pb.collection("days").create({
        scope: scopeA.id,
        created_by: kelby.id,
        trip: trip.id,
        ...d,
        ship_time_offset_min: 0,
      })
    )
  }

  // --- places (T5, two+) ---
  const placeGib = await pb.collection("places").create({
    scope: scopeA.id,
    created_by: kelby.id,
    name: "Gibraltar Rock",
    country: "UK territory",
    type: "attraction",
    coords: { lat: 36.1408, lon: -5.3536 },
  })
  const placePd = await pb.collection("places").create({
    scope: scopeA.id,
    created_by: kelby.id,
    name: "Ponta Delgada Marina",
    country: "Portugal",
    type: "port",
    coords: { lat: 37.7394, lon: -25.6687 },
  })

  // --- occasions (2+ per a couple of days) ---
  const occExcursion = await pb.collection("occasions").create({
    scope: scopeA.id,
    created_by: kelby.id,
    day: days[4].id, // Ponta Delgada
    kind: "excursion",
    start: "09:00",
    end: "14:00",
    dress_code: "casual",
    exposure: "outdoor",
    activity_level: "high",
  })
  const occDinner = await pb.collection("occasions").create({
    scope: scopeA.id,
    created_by: kelby.id,
    day: days[4].id,
    kind: "dinner",
    start: "18:30",
    end: "21:00",
    dress_code: "smart casual",
    exposure: "indoor",
    activity_level: "low",
  })
  const occShow = await pb.collection("occasions").create({
    scope: scopeA.id,
    created_by: kelby.id,
    day: days[3].id, // sea day
    kind: "show",
    start: "20:00",
    end: "21:30",
    dress_code: "evening",
    exposure: "indoor",
    activity_level: "low",
  })

  // --- activities ---
  await pb.collection("activities").create({
    scope: scopeA.id,
    created_by: kelby.id,
    occasion: occExcursion.id,
    place: placePd.id,
    cost: 89,
    booking_ref: "NCL-AZORES-01",
    cash_required: false,
    status: "booked",
  })
  await pb.collection("activities").create({
    scope: scopeA.id,
    created_by: kelby.id,
    occasion: occDinner.id,
    cost: 0,
    status: "planned",
  })

  // --- travelers (one per person, personal or couple scope) ---
  const travKelby = await pb.collection("travelers").create({
    scope: scopeD.id,
    created_by: kelby.id,
    user: kelby.id,
    sizes: { shirt: "L", shoe: 11 },
    dietary: { notes: "none" },
  })
  const travJill = await pb.collection("travelers").create({
    scope: scopeE.id,
    created_by: jill.id,
    user: jill.id,
    sizes: { dress: 8, shoe: 7 },
    dietary: { notes: "none" },
  })
  const travClint = await pb.collection("travelers").create({
    scope: scopeC.id,
    created_by: clint.id,
    user: clint.id,
    sizes: { shirt: "XL" },
  })
  const travDawnell = await pb.collection("travelers").create({
    scope: scopeC.id,
    created_by: clint.id,
    user: dawnell.id,
    sizes: { dress: 10 },
  })

  // --- documents (T2) — Kelby passport in D; Jill passport in E; couple share in B ---
  await pb.collection("documents").create({
    scope: scopeD.id,
    created_by: kelby.id,
    traveler: travKelby.id,
    kind: "passport",
    label: "Kelby US passport",
    expires_on: "2032-04-15",
    remediation_days: 42,
  })
  await pb.collection("documents").create({
    scope: scopeE.id,
    created_by: jill.id,
    traveler: travJill.id,
    kind: "passport",
    label: "Jill US passport",
    expires_on: "2031-11-02",
    remediation_days: 42,
  })
  await pb.collection("documents").create({
    scope: scopeB.id,
    created_by: kelby.id,
    kind: "insurance",
    label: "Couple travel insurance",
    expires_on: "2026-10-20",
  })

  // --- med_plans (T2) ---
  await pb.collection("med_plans").create({
    scope: scopeD.id,
    created_by: kelby.id,
    traveler: travKelby.id,
    drug: "Atorvastatin",
    form: "tablet",
    schedule: { time: "21:00", ship: true },
  })
  await pb.collection("med_plans").create({
    scope: scopeE.id,
    created_by: jill.id,
    traveler: travJill.id,
    drug: "Vitamin D",
    form: "capsule",
    schedule: { time: "08:00", ship: true },
  })

  // --- tasks (T1) ---
  await pb.collection("tasks").create({
    scope: scopeA.id,
    created_by: kelby.id,
    title: "Confirm passport validity for Schengen",
    due_rule: "depart - 42d",
    lead_days: 42,
    status: "open",
    module: "documents",
  })
  await pb.collection("tasks").create({
    scope: scopeA.id,
    created_by: kelby.id,
    title: "Book Barcelona homebound flight",
    due_rule: "depart - 21d",
    lead_days: 21,
    status: "open",
    module: "timeline",
  })
  await pb.collection("tasks").create({
    scope: scopeB.id,
    created_by: kelby.id,
    title: "Pack formal night outfits",
    status: "open",
    module: "wardrobe",
  })

  // --- expenses (T2) ---
  await pb.collection("expenses").create({
    scope: scopeA.id,
    created_by: kelby.id,
    trip: trip.id,
    day: days[0].id,
    amount: 120,
    currency: "USD",
    payer: kelby.id,
    split_rule: "equal4",
    note: "Embark taxi share",
  })
  await pb.collection("expenses").create({
    scope: scopeB.id,
    created_by: jill.id,
    trip: trip.id,
    amount: 45,
    currency: "EUR",
    payer: jill.id,
    split_rule: "couple",
    note: "Madeira café",
  })
  await pb.collection("expenses").create({
    scope: scopeC.id,
    created_by: clint.id,
    trip: trip.id,
    amount: 30,
    currency: "EUR",
    payer: clint.id,
    note: "Ibiza gelato",
  })

  // --- cash_plans (T1) ---
  await pb.collection("cash_plans").create({
    scope: scopeA.id,
    created_by: kelby.id,
    trip: trip.id,
    country: "Canada",
    currency: "CAD",
    amount: 200,
    denominations: { "20": 10 },
    reasons: ["tips", "taxi"],
  })
  await pb.collection("cash_plans").create({
    scope: scopeA.id,
    created_by: kelby.id,
    trip: trip.id,
    country: "Portugal",
    currency: "EUR",
    amount: 300,
    denominations: { "50": 4, "20": 5 },
    reasons: ["shore cash", "cafés"],
  })
  await pb.collection("cash_plans").create({
    scope: scopeB.id,
    created_by: kelby.id,
    trip: trip.id,
    country: "Spain",
    currency: "EUR",
    amount: 150,
    reasons: ["personal buffer"],
  })

  // --- wardrobe ---
  const itemK1 = await pb.collection("items").create({
    scope: scopeB.id,
    created_by: kelby.id,
    traveler: travKelby.id,
    category: "shirt",
    name: "Navy blazer shirt",
    attributes: { color: "navy", formal: true },
    state: "owned",
  })
  const itemJ1 = await pb.collection("items").create({
    scope: scopeB.id,
    created_by: jill.id,
    traveler: travJill.id,
    category: "dress",
    name: "Black evening dress",
    attributes: { color: "black", formal: true },
    state: "owned",
  })
  const itemC1 = await pb.collection("items").create({
    scope: scopeC.id,
    created_by: clint.id,
    traveler: travClint.id,
    category: "shirt",
    name: "Clint polo",
    state: "owned",
  })
  await pb.collection("items").create({
    scope: scopeC.id,
    created_by: clint.id,
    traveler: travDawnell.id,
    category: "dress",
    name: "Dawnell sundress",
    state: "owned",
  })

  await pb.collection("outfits").create({
    scope: scopeB.id,
    created_by: kelby.id,
    occasion: occDinner.id,
    traveler: travJill.id,
    items: [itemJ1.id],
    score: 0.9,
  })
  await pb.collection("outfits").create({
    scope: scopeB.id,
    created_by: kelby.id,
    occasion: occShow.id,
    traveler: travKelby.id,
    items: [itemK1.id],
    score: 0.8,
  })

  // T3 — attribute packs / quotas (Scope B private module authorship)
  const pack = await pb.collection("attribute_packs").create({
    scope: scopeB.id,
    created_by: kelby.id,
    name: "Neckline plan",
    rules: { version: 1, note: "private module pack" },
  })
  await pb.collection("attribute_packs").create({
    scope: scopeB.id,
    created_by: kelby.id,
    name: "Formal nights",
    rules: { nights: 4 },
  })
  await pb.collection("quota_targets").create({
    scope: scopeB.id,
    created_by: kelby.id,
    pack: pack.id,
    key: "v_neck_min",
    target: 3,
  })
  await pb.collection("quota_targets").create({
    scope: scopeB.id,
    created_by: kelby.id,
    pack: pack.id,
    key: "strapless_max",
    target: 1,
  })

  // --- devices (T4) ---
  const devKelby = await pb.collection("devices").create({
    scope: scopeD.id,
    created_by: kelby.id,
    user: kelby.id,
    label: "Kelby Pixel",
    platform: "android",
  })
  const devJill = await pb.collection("devices").create({
    scope: scopeE.id,
    created_by: jill.id,
    user: jill.id,
    label: "Jill Pixel",
    platform: "android",
  })
  await pb.collection("devices").create({
    scope: scopeC.id,
    created_by: clint.id,
    user: clint.id,
    label: "Clint phone",
    platform: "android",
  })

  // --- memories (T4) with file for assertion 9 ---
  const memJillPrivate = await pb.collection("memories").create({
    scope: scopeE.id,
    created_by: jill.id,
    day: days[4].id,
    kind: "photo",
    media: formFile("jill-azores.png", TINY_PNG),
    captured_at: "2026-10-04T11:22:00",
    device: devJill.id,
    ship_time: "2026-10-04T11:22:00",
    caption: "Jill private Azores photo — unpromoted",
  })
  const memKelbyPrivate = await pb.collection("memories").create({
    scope: scopeD.id,
    created_by: kelby.id,
    day: days[6].id,
    kind: "photo",
    media: formFile("kelby-gib.png", TINY_PNG),
    captured_at: "2026-10-07T10:00:00",
    device: devKelby.id,
    caption: "Kelby Gibraltar rock",
  })
  // Scope B shared journal note (still T4 until promotion path copies)
  await pb.collection("memories").create({
    scope: scopeB.id,
    created_by: kelby.id,
    day: days[0].id,
    kind: "note",
    caption: "Embark day note for couple",
  })
  await pb.collection("memories").create({
    scope: scopeC.id,
    created_by: clint.id,
    day: days[9].id,
    kind: "note",
    caption: "Clint Ibiza note",
  })

  // --- albums + album_media ---
  const albumB = await pb.collection("albums").create({
    scope: scopeB.id,
    created_by: kelby.id,
    audience_label: "Kelby & Jill — family",
  })
  const albumA = await pb.collection("albums").create({
    scope: scopeA.id,
    created_by: kelby.id,
    audience_label: "Trip group album",
  })
  // album_media only for rows the author can see — couple album uses promoted path later;
  // seed a join in Scope B pointing at a Scope B memory.
  const memB = await pb.collection("memories").create({
    scope: scopeB.id,
    created_by: jill.id,
    day: days[5].id,
    kind: "photo",
    media: formFile("madeira-share.png", TINY_PNG),
    caption: "Madeira couple photo",
  })
  await pb.collection("album_media").create({
    scope: scopeB.id,
    created_by: kelby.id,
    album: albumB.id,
    memory: memB.id,
  })
  await pb.collection("album_media").create({
    scope: scopeA.id,
    created_by: kelby.id,
    album: albumA.id,
    memory: memB.id, // cross-scope memory id is fine as a pointer; access is on album_media row
  })

  // --- share_proposals (T4) ---
  await pb.collection("share_proposals").create({
    scope: scopeE.id,
    created_by: jill.id,
    memory: memJillPrivate.id,
    target_scope: scopeB.id,
    status: "pending",
  })
  await pb.collection("share_proposals").create({
    scope: scopeD.id,
    created_by: kelby.id,
    memory: memKelbyPrivate.id,
    target_scope: scopeA.id,
    status: "pending",
  })

  // --- conflicts ---
  await pb.collection("conflicts").create({
    scope: scopeA.id,
    created_by: kelby.id,
    entity_ref: `days/${days[7].id}`,
    field: "port_name",
    versions: [
      { by: kelby.id, value: "Motril" },
      { by: clint.id, value: "Motril Marina" },
    ],
    participants: [kelby.id, clint.id],
    resolution: "",
  })
  await pb.collection("conflicts").create({
    scope: scopeB.id,
    created_by: jill.id,
    entity_ref: "outfits/pending",
    field: "items",
    versions: [{ by: jill.id, value: [itemJ1.id] }],
    participants: [jill.id, kelby.id],
  })

  // --- device_clocks (T4) ---
  await pb.collection("device_clocks").create({
    scope: scopeD.id,
    created_by: kelby.id,
    device: devKelby.id,
    segment: segSail.id,
    detected_offset: -240,
    confidence: 0.7,
  })
  await pb.collection("device_clocks").create({
    scope: scopeE.id,
    created_by: jill.id,
    device: devJill.id,
    segment: segSail.id,
    detected_offset: -240,
    confidence: 0.6,
  })

  // --- sources + facts (T5) ---
  const srcNcl = await pb.collection("sources").create({
    scope: scopeA.id,
    created_by: kelby.id,
    name: "NCL Escape deck plans",
    url: "https://www.ncl.com/",
    class: "vendor",
  })
  const srcEes = await pb.collection("sources").create({
    scope: scopeA.id,
    created_by: kelby.id,
    name: "EU EES official",
    class: "official",
  })
  await pb.collection("facts").create({
    scope: scopeA.id,
    created_by: kelby.id,
    subject_ref: "place/gibraltar",
    key: "currency",
    value: { primary: "GBP", also: "EUR" },
    source: srcNcl.id,
    observed_on: "2026-08-01",
    confidence: 0.95,
  })
  await pb.collection("facts").create({
    scope: scopeA.id,
    created_by: kelby.id,
    subject_ref: "entry/schengen",
    key: "ees_operational",
    value: { since: "2026-04" },
    source: srcEes.id,
    observed_on: "2026-08-01",
    confidence: 0.9,
  })

  // --- sync_log (T4) ---
  await pb.collection("sync_log").create({
    scope: scopeD.id,
    created_by: kelby.id,
    device: devKelby.id,
    status: "ok",
    detail: "initial seed sync",
  })
  await pb.collection("sync_log").create({
    scope: scopeE.id,
    created_by: jill.id,
    device: devJill.id,
    status: "ok",
    detail: "initial seed sync",
  })

  // Re-fetch scopes so visible_peers hooks have run; force peer recompute via
  // a no-op membership rewrite if needed.
  for (const s of Object.values(scopes)) {
    const fresh = await pb.collection("scopes").getOne(s.id)
    await pb.collection("scopes").update(s.id, {
      members: fresh.members,
      editors: fresh.editors,
      owners: fresh.owners,
    })
  }

  const result = {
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
      couplePhoto: memB.id,
    },
    files: {
      jillPrivate: memJillPrivate.media,
    },
    attributePack: pack.id,
    items: { j1: itemJ1.id, k1: itemK1.id, c1: itemC1.id },
    devices: { kelby: devKelby.id, jill: devJill.id },
  }

  return result
}


