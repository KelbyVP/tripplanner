/**
 * Seed the reference trip (product-spec.md §9.7).
 * Table-driven rows where possible; returns ids for the isolation suite.
 */

import PocketBase from "pocketbase"

const PASSWORD = "TestPass-Escape-2026!"

const TINY_PNG = Buffer.from(
  "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==",
  "base64"
)

function formFile(name, buf, type = "image/png") {
  return new File([buf], name, { type })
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

  const kelby = await createUser(pb, "kelby@tripplanner.test", "Kelby")
  const jill = await createUser(pb, "jill@tripplanner.test", "Jill")
  const clint = await createUser(pb, "clint@tripplanner.test", "Clint")
  const dawnell = await createUser(pb, "dawnell@tripplanner.test", "Dawnell")
  const outsider = await createUser(pb, "outsider@tripplanner.test", "Outsider")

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
    enabled_modules: ["wardrobe", "private", "journal"],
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
  const days = await bulk(
    pb,
    "days",
    dayDefs.map((d) => ({
      scope: sc("A"),
      created_by: kelby.id,
      trip: trip.id,
      ship_time_offset_min: 0,
      ...d,
    }))
  )

  const [placeGib, placePd] = await bulk(pb, "places", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      name: "Gibraltar Rock",
      country: "UK territory",
      type: "attraction",
      coords: { lat: 36.1408, lon: -5.3536 },
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      name: "Ponta Delgada Marina",
      country: "Portugal",
      type: "port",
      coords: { lat: 37.7394, lon: -25.6687 },
    },
  ])

  const [occExcursion, occDinner, occShow] = await bulk(pb, "occasions", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      day: days[4].id,
      kind: "excursion",
      start: "09:00",
      end: "14:00",
      dress_code: "casual",
      exposure: "outdoor",
      activity_level: "high",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      day: days[4].id,
      kind: "dinner",
      start: "18:30",
      end: "21:00",
      dress_code: "smart casual",
      exposure: "indoor",
      activity_level: "low",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      day: days[3].id,
      kind: "show",
      start: "20:00",
      end: "21:30",
      dress_code: "evening",
      exposure: "indoor",
      activity_level: "low",
    },
  ])

  await bulk(pb, "activities", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occExcursion.id,
      place: placePd.id,
      cost: 89,
      booking_ref: "NCL-AZORES-01",
      cash_required: false,
      status: "booked",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      occasion: occDinner.id,
      cost: 0,
      status: "planned",
    },
  ])

  const [travKelby, travJill, travClint, travDawnell] = await bulk(pb, "travelers", [
    {
      scope: sc("D"),
      created_by: kelby.id,
      user: kelby.id,
      sizes: { shirt: "L", shoe: 11 },
      dietary: { notes: "none" },
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      user: jill.id,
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
      remediation_days: 42,
    },
    {
      scope: sc("E"),
      created_by: jill.id,
      traveler: travJill.id,
      kind: "passport",
      label: "Jill US passport",
      expires_on: "2031-11-02",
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
      day: days[0].id,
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

  await bulk(pb, "cash_plans", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      trip: trip.id,
      country: "Canada",
      currency: "CAD",
      amount: 200,
      denominations: { "20": 10 },
      reasons: ["tips", "taxi"],
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      trip: trip.id,
      country: "Portugal",
      currency: "EUR",
      amount: 300,
      denominations: { "50": 4, "20": 5 },
      reasons: ["shore cash", "cafés"],
    },
    {
      scope: sc("B"),
      created_by: kelby.id,
      trip: trip.id,
      country: "Spain",
      currency: "EUR",
      amount: 150,
      reasons: ["personal buffer"],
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
        day: days[4].id,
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
        day: days[6].id,
        kind: "photo",
        media: formFile("kelby-gib.png", TINY_PNG),
        captured_at: "2026-10-07T10:00:00",
        device: devKelby.id,
        caption: "Kelby Gibraltar rock",
      },
      {
        scope: sc("B"),
        created_by: kelby.id,
        day: days[0].id,
        kind: "note",
        caption: "Embark day note for couple",
      },
      {
        scope: sc("C"),
        created_by: clint.id,
        day: days[9].id,
        kind: "note",
        caption: "Clint Ibiza note",
      },
      {
        scope: sc("B"),
        created_by: jill.id,
        day: days[5].id,
        kind: "photo",
        media: formFile("madeira-share.png", TINY_PNG),
        caption: "Madeira couple photo",
      },
      {
        scope: sc("A"),
        created_by: kelby.id,
        day: days[0].id,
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
      entity_ref: `days/${days[7].id}`,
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

  const [srcNcl, srcEes] = await bulk(pb, "sources", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      name: "NCL Escape deck plans",
      url: "https://www.ncl.com/",
      class: "vendor",
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
      name: "EU EES official",
      class: "official",
    },
  ])

  await bulk(pb, "facts", [
    {
      scope: sc("A"),
      created_by: kelby.id,
      subject_ref: "place/gibraltar",
      key: "currency",
      value: { primary: "GBP", also: "EUR" },
      source: srcNcl.id,
      observed_on: "2026-08-01",
      confidence: 0.95,
    },
    {
      scope: sc("A"),
      created_by: kelby.id,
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
    placeGib: placeGib.id,
  }
}
