/**
 * TripPlanner — Feature overview for Jill
 * Warm, non-technical Word document with UI mockups.
 */
const {
  Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell,
  ImageRun, Header, Footer, AlignmentType, LevelFormat,
  BorderStyle, WidthType, ShadingType,
  VerticalAlign, PageNumber, PageBreak,
} = require("docx");
const fs = require("fs");
const path = require("path");

const ASSETS = path.join(__dirname, "assets");
const OUT = path.join(__dirname, "TripPlanner-for-Jill.docx");

const TEAL = "0D7377";
const TEAL_SOFT = "E8F4F4";
const CORAL = "E85A4F";
const CORAL_SOFT = "FDE8E6";
const GOLD = "F4A261";
const GOLD_SOFT = "FFF3E0";
const NAVY = "1B3A4B";
const WARM_BG = "F7F2EB";
const MUTED = "5A6A75";
const WHITE = "FFFFFF";
const LINE = "E5D9C8";

const PAGE_W = 12240;
const PAGE_H = 15840;
const MARGIN_LR = 720;
const CONTENT_W = PAGE_W - MARGIN_LR * 2;

function load(name) {
  return fs.readFileSync(path.join(ASSETS, name));
}

function img(name, widthPx, heightPx, alt) {
  return new ImageRun({
    type: name.endsWith(".jpg") || name.endsWith(".jpeg") ? "jpg" : "png",
    data: load(name),
    transformation: { width: widthPx, height: heightPx },
    altText: { name: alt, description: alt, title: alt },
  });
}

const PHONE_W = 300;
const PHONE_H = 604;

const noBorder = {
  top: { style: BorderStyle.NONE, size: 0, color: WHITE },
  bottom: { style: BorderStyle.NONE, size: 0, color: WHITE },
  left: { style: BorderStyle.NONE, size: 0, color: WHITE },
  right: { style: BorderStyle.NONE, size: 0, color: WHITE },
};

function spacer(twips = 120) {
  return new Paragraph({
    spacing: { before: 0, after: 0, line: twips },
    children: [new TextRun({ text: "", size: 2 })],
  });
}

function body(text, opts = {}) {
  return new Paragraph({
    spacing: { before: opts.before ?? 60, after: opts.after ?? 100 },
    alignment: opts.align || AlignmentType.LEFT,
    children: [
      new TextRun({
        text,
        font: "Calibri",
        size: opts.size || 22,
        color: opts.color || NAVY,
        italics: !!opts.italics,
        bold: !!opts.bold,
      }),
    ],
  });
}

function featureHeading(emoji, title, color = TEAL) {
  return new Paragraph({
    spacing: { before: 280, after: 120 },
    border: {
      bottom: { style: BorderStyle.SINGLE, size: 12, color, space: 4 },
    },
    children: [
      new TextRun({
        text: `${emoji}  ${title}`,
        font: "Calibri",
        size: 28,
        bold: true,
        color,
      }),
    ],
  });
}

function callout(text, fill, accent) {
  return new Table({
    width: { size: CONTENT_W, type: WidthType.DXA },
    columnWidths: [CONTENT_W],
    rows: [
      new TableRow({
        children: [
          new TableCell({
            borders: {
              top: { style: BorderStyle.SINGLE, size: 4, color: accent },
              bottom: { style: BorderStyle.SINGLE, size: 4, color: accent },
              left: { style: BorderStyle.SINGLE, size: 24, color: accent },
              right: { style: BorderStyle.SINGLE, size: 4, color: accent },
            },
            width: { size: CONTENT_W, type: WidthType.DXA },
            shading: { fill, type: ShadingType.CLEAR },
            margins: { top: 100, bottom: 100, left: 160, right: 160 },
            children: [
              new Paragraph({
                children: [
                  new TextRun({
                    text,
                    font: "Calibri",
                    size: 20,
                    color: NAVY,
                  }),
                ],
              }),
            ],
          }),
        ],
      }),
    ],
  });
}

function phoneCell(file, caption, widthDxA) {
  return new TableCell({
    borders: noBorder,
    width: { size: widthDxA, type: WidthType.DXA },
    verticalAlign: VerticalAlign.TOP,
    margins: { top: 40, bottom: 40, left: 40, right: 40 },
    children: [
      new Paragraph({
        alignment: AlignmentType.CENTER,
        children: [img(file, PHONE_W, PHONE_H, caption)],
      }),
      new Paragraph({
        alignment: AlignmentType.CENTER,
        spacing: { before: 80, after: 40 },
        children: [
          new TextRun({
            text: caption,
            font: "Calibri",
            size: 16,
            color: MUTED,
            italics: true,
          }),
        ],
      }),
    ],
  });
}

function twoPhones(file1, cap1, file2, cap2) {
  const half = Math.floor(CONTENT_W / 2);
  return new Table({
    width: { size: CONTENT_W, type: WidthType.DXA },
    columnWidths: [half, half],
    rows: [
      new TableRow({
        children: [
          phoneCell(file1, cap1, half),
          phoneCell(file2, cap2, half),
        ],
      }),
    ],
  });
}

function colorBand(fill, children) {
  return new Table({
    width: { size: CONTENT_W, type: WidthType.DXA },
    columnWidths: [CONTENT_W],
    rows: [
      new TableRow({
        children: [
          new TableCell({
            borders: noBorder,
            width: { size: CONTENT_W, type: WidthType.DXA },
            shading: { fill, type: ShadingType.CLEAR },
            margins: { top: 140, bottom: 140, left: 200, right: 200 },
            children,
          }),
        ],
      }),
    ],
  });
}

function bullet(text) {
  return new Paragraph({
    numbering: { reference: "bullets", level: 0 },
    spacing: { before: 40, after: 40 },
    children: [
      new TextRun({ text, font: "Calibri", size: 21, color: NAVY }),
    ],
  });
}

function checkItem(text) {
  return new Paragraph({
    numbering: { reference: "checks", level: 0 },
    spacing: { before: 50, after: 50 },
    children: [
      new TextRun({ text, font: "Calibri", size: 21, color: NAVY }),
    ],
  });
}

async function main() {
  const children = [
    new Paragraph({
      alignment: AlignmentType.CENTER,
      spacing: { after: 160 },
      children: [img("cover-hero.jpg", 720, 405, "Cruise harbor illustration")],
    }),
    colorBand(TEAL, [
      new Paragraph({
        alignment: AlignmentType.CENTER,
        spacing: { after: 40 },
        children: [
          new TextRun({
            text: "FOR JILL",
            font: "Calibri",
            size: 18,
            bold: true,
            color: "A8DADC",
          }),
        ],
      }),
      new Paragraph({
        alignment: AlignmentType.CENTER,
        spacing: { after: 60 },
        children: [
          new TextRun({
            text: "Our Trip App",
            font: "Calibri",
            size: 48,
            bold: true,
            color: WHITE,
          }),
        ],
      }),
      new Paragraph({
        alignment: AlignmentType.CENTER,
        children: [
          new TextRun({
            text: "A simple look at the features we are considering",
            font: "Calibri",
            size: 22,
            color: "E0F2F1",
          }),
        ],
      }),
    ]),
    spacer(160),
    body(
      "Hi Jill — Kelby is building a phone app for our trips. Cruises first. The first real test is our Norwegian Escape sailing: New York to Barcelona, September 26 to October 12, 2026."
    ),
    body(
      "Nothing is built yet. This booklet is only a picture of the ideas. The sketches show how the screens might look. They are not final."
    ),
    body(
      "Please read it when you have a quiet moment. Mark anything you love, anything you do not need, and anything we forgot. Your notes guide what we build."
    ),
    callout(
      "The big idea: one app that helps us plan the trip, live the trip (even with no internet mid-ocean), and keep the memories afterward — without drowning us in busywork.",
      TEAL_SOFT,
      TEAL
    ),
    spacer(160),
    colorBand(GOLD_SOFT, [
      new Paragraph({
        spacing: { after: 60 },
        children: [
          new TextRun({
            text: "What we need from you",
            font: "Calibri",
            size: 22,
            bold: true,
            color: NAVY,
          }),
        ],
      }),
      bullet("What is missing that would help you?"),
      bullet("What feels like too much?"),
      bullet("What should work offline on the ship?"),
      bullet("Any privacy worries about photos or personal details?"),
    ]),

    new Paragraph({ children: [new PageBreak()] }),

    featureHeading("☀️", "How a day might feel"),
    body(
      "Open the app in the morning. You see today’s port, the real weather, what still needs a look (like a passport check), tonight’s dress code, and whether you still need local cash. One place. Plain language."
    ),
    twoPhones(
      "phone-today.png",
      "Morning: the day at a glance",
      "phone-return-ship.png",
      "Ashore: time to head back"
    ),
    spacer(100),
    callout(
      "The most important live feature: get-back-to-the-ship alerts. The ship does not wait. The app counts down from where you are, works with GPS even when phone data is off, and can nudge the whole group if someone is running late.",
      CORAL_SOFT,
      CORAL
    ),

    new Paragraph({ children: [new PageBreak()] }),

    featureHeading("📋", "Before we sail — gentle nudges, early enough"),
    body(
      "The app does not wait for us to remember. It raises each need with enough lead time to fix it. A passport renewal can take weeks. We should hear about it the moment the trip is on the calendar — not thirty days out."
    ),
    body("Examples of early prompts:", { bold: true, before: 120 }),
    bullet("Passport still valid long enough for every country on the trip"),
    bullet("Any visa or entry form that needs advance work"),
    bullet("Travel insurance and final payment dates"),
    bullet("Dining and shore-excursion windows (popular slots go fast)"),
    bullet("Cash ordered from the bank before departure"),
    bullet("Card travel notices so the bank does not freeze a card abroad"),
    bullet("Medications refilled with a little extra for delays"),
    spacer(80),
    callout(
      "Each reminder belongs to a person. Your passport is your task. Kelby’s is his. Confirm once with a date, and the app stops asking — unless something changes.",
      TEAL_SOFT,
      TEAL
    ),

    featureHeading("💶", "Money without the spreadsheet headache"),
    body(
      "Plan the trip budget, track what we actually spend, and see whether packages (drinks, Wi‑Fi, specialty dining) are worth it for this sailing. Onboard credit and daily service charges are in the picture, not surprises."
    ),
    body(
      "For this Escape itinerary we touch four currencies: U.S. dollars, Canadian dollars, euros, and a little sterling in Gibraltar. The cash planner answers the practical questions in plain English."
    ),
    twoPhones(
      "phone-cash.png",
      "How much cash, which currency, why",
      "phone-port.png",
      "Honest time ashore + what fits"
    ),
    spacer(60),
    body("For each country the app can say:", { bold: true }),
    bullet("Which currency to carry"),
    bullet("About how much for the two of us across those port days"),
    bullet("Small bills, because vendors rarely break a large note"),
    bullet("Where cards usually work — and where they do not"),
    bullet("Local tipping norms in cash"),

    new Paragraph({ children: [new PageBreak()] }),

    featureHeading("🗺️", "Port days that fit the real clock"),
    body(
      "A nine-hour published call can shrink to five useful hours after tendering, walking into town, and leaving a safety buffer. The app shows the honest number first — then suggests things that actually fit."
    ),
    body(
      "Each idea is ranked by time fit, your interests, walking effort, weather, cost, and whether the four of us should stick together or split for a few hours."
    ),
    body(
      "If something needs more hours than you have (a full-day volcano tour on a short tender port), the app says so up front. No guilt. Just a clear “skip this time.”"
    ),

    featureHeading("👗", "Packing that matches the trip — not a generic list"),
    body(
      "This Escape crosses cool Canada and warmer Mediterranean days in one suitcase. The hard problem is not “what outfit for Tuesday dinner.” It is “what goes in the bag at all.”"
    ),
    body(
      "The packing helper looks at every day, the weather range, dress codes, and activity (walk, swim, formal night). Then it builds a list with a reason on each line — and names what you can leave home."
    ),
    twoPhones(
      "phone-packing.png",
      "What to pack (and what to skip)",
      "phone-outfits.png",
      "A different outfit for each part of the day"
    ),
    spacer(60),
    body(
      "Once the bag is set, each day shows outfits per occasion — excursion, lunch, dinner, show — because a snorkel morning and a dress-up night are not the same clothes."
    ),
    bullet("Lock a favorite piece and rebuild the rest around it"),
    bullet("Flag gaps early (“you need one warm layer for cold dining rooms”)"),
    bullet("Optional visual try-on at home, before you pack"),
    bullet("After the trip, the app notices what you actually wore — and remembers for next time"),

    new Paragraph({ children: [new PageBreak()] }),

    featureHeading("💊", "Health & medication (private to you)"),
    body(
      "Medication plans live in your personal space — not on the shared trip board. The app can help with supply for the full length of the trip (plus delay margin), carry-on rules for needles or cooling cases, and a simple emergency card you can show if needed."
    ),
    body(
      "Ship clocks jump eastbound on this sailing. Interval medications need a clear schedule against ship time. The app does the clock math and always reminds you to confirm changes with your doctor — it never pretends to give medical advice."
    ),
    body(
      "Some countries restrict drugs that are routine at home. The app checks your list against each country on the itinerary early, while there is still time for paperwork."
    ),

    featureHeading("🎙️", "Memories without homework"),
    body(
      "Voice notes are the main journal tool: one button, works with the screen locked, no Wi‑Fi. Photos file themselves by day and place. At the end of a day the app drafts a short journal entry from what it already knows — you edit, you do not start from a blank page."
    ),
    twoPhones(
      "phone-journal.png",
      "Voice notes + a drafted journal",
      "phone-privacy.png",
      "Nothing shared until you approve"
    ),
    spacer(80),
    callout(
      "Private by default. Every photo starts as yours alone. Nothing goes to a shared album, family link, or group pool until you review and approve. The app also gently holds back things you probably do not mean to share — like a photo of a passport — and lets you decide.",
      CORAL_SOFT,
      CORAL
    ),
    body("Albums are per audience, not one dump for the whole trip:", {
      bold: true,
      before: 140,
    }),
    bullet("One album for our family"),
    bullet("One for Clint & Dawnell’s family"),
    bullet("One for “the four of us,” only with photos each person chose to share"),
    body(
      "You can turn a finished album into a web link for family, a print book, a short video reel, or a simple folder of files. Links can expire and can be revoked."
    ),

    new Paragraph({ children: [new PageBreak()] }),

    featureHeading("👥", "Traveling as a couple — and as four"),
    body(
      "Kelby, you, Clint, and Dawnell share one trip. That does not mean everyone sees everything. Shared things (itinerary, group budget, meeting points) live in a shared space. Couple-only and personal items stay private. Each person only ever sees the spaces they belong to."
    ),
    body("Handy group tools we are considering:", { bold: true }),
    bullet("Shared expenses with a fair split at the end"),
    bullet("Excursion voting — and a gentle “maybe split the party” suggestion"),
    bullet("Meeting points that work even when ship Wi‑Fi does not"),
    bullet("Who is bringing the sunscreen (packing assignments)"),
    bullet("On a port day: who is where, and who is closest to needing to head back"),

    featureHeading("📡", "It works mid-ocean"),
    body(
      "Ship internet is slow, costly, or gone. The app is built to do its whole job offline. Before you leave the dock it can pre-load maps, port info, tickets, currency notes, and your plans. When signal returns, it quietly syncs."
    ),
    body(
      "If two people change the same plan while offline, the app does not silently pick a winner. It shows both versions, lets you talk it through, and only then marks it settled. Money and bookings always wait for a human choice."
    ),

    featureHeading("✈️", "Flights & the way home"),
    body(
      "This sailing is one-way — we fly home from Barcelona, not New York. The app can compare flight options with the real risk that matters: missing the ship on the way out, or a tight connection after disembarkation. “Fly in a day early” sits next to same-day options with the true cost of a hotel night versus a missed cruise."
    ),

    featureHeading("📔", "After we are home"),
    body("The trip keeps teaching the next one."),
    bullet("A year later: “One year ago today, you were in Santorini” — one photo, one line"),
    bullet("What we packed and never wore"),
    bullet("What we spent versus what we planned"),
    bullet("Which excursions and operators we would book again"),
    bullet("Notes we wish we had left for our future selves"),

    new Paragraph({ children: [new PageBreak()] }),

    featureHeading("✨", "Feature map — at a glance"),
    body("Everything under consideration, in one list. Check what matters to you.", {
      italics: true,
      after: 120,
    }),
    colorBand(WARM_BG, [
      checkItem("Morning “today” screen with port, weather, and evening plans"),
      checkItem("Early reminders (passports, payments, reservations, cash, meds)"),
      checkItem("Budget, packages, and onboard credit tracking"),
      checkItem("Cash plan per country (amount, bills, tips, cards vs cash)"),
      checkItem("Honest time-ashore for each port"),
      checkItem("Port ideas that fit the real hours and weather"),
      checkItem("Get-back-to-ship countdown (works offline with GPS)"),
      checkItem("Group view of who is still out in town"),
      checkItem("Packing list built from itinerary + weather + dress codes"),
      checkItem("Outfits for each part of the day"),
      checkItem("Optional clothing try-on photos before packing"),
      checkItem("Private medication and health helpers"),
      checkItem("One-tap voice journal (no Wi‑Fi)"),
      checkItem("Photos auto-sorted by day and place"),
      checkItem("Draft journal entries you only need to edit"),
      checkItem("Private-by-default photos; share only what you approve"),
      checkItem("Separate albums for family vs. the four of us"),
      checkItem("Web album / print book / short video for family"),
      checkItem("Shared expenses and meeting points with Clint & Dawnell"),
      checkItem("Full offline use on sea days"),
      checkItem("Flight comparisons with missed-ship risk"),
      checkItem("Year-later memory nudges and trip lessons"),
    ]),

    spacer(160),
    featureHeading("✍️", "Your notes"),
    body("Write freely. There are no wrong answers.", { italics: true }),
    spacer(60),
    colorBand(TEAL_SOFT, [
      new Paragraph({
        spacing: { after: 60 },
        children: [
          new TextRun({
            text: "I especially want…",
            font: "Calibri",
            size: 20,
            bold: true,
            color: TEAL,
          }),
        ],
      }),
      spacer(700),
    ]),
    spacer(100),
    colorBand(CORAL_SOFT, [
      new Paragraph({
        spacing: { after: 60 },
        children: [
          new TextRun({
            text: "I do not need / please drop…",
            font: "Calibri",
            size: 20,
            bold: true,
            color: CORAL,
          }),
        ],
      }),
      spacer(700),
    ]),
    spacer(100),
    colorBand(GOLD_SOFT, [
      new Paragraph({
        spacing: { after: 60 },
        children: [
          new TextRun({
            text: "Please add…",
            font: "Calibri",
            size: 20,
            bold: true,
            color: "B86B2A",
          }),
        ],
      }),
      spacer(700),
    ]),
    spacer(100),
    colorBand(WARM_BG, [
      new Paragraph({
        spacing: { after: 60 },
        children: [
          new TextRun({
            text: "Other thoughts…",
            font: "Calibri",
            size: 20,
            bold: true,
            color: NAVY,
          }),
        ],
      }),
      spacer(900),
    ]),
    spacer(240),
    colorBand(NAVY, [
      new Paragraph({
        alignment: AlignmentType.CENTER,
        spacing: { after: 40 },
        children: [
          new TextRun({
            text: "Thank you for reading",
            font: "Calibri",
            size: 26,
            bold: true,
            color: WHITE,
          }),
        ],
      }),
      new Paragraph({
        alignment: AlignmentType.CENTER,
        children: [
          new TextRun({
            text: "We will not write a line of app code until you have had your say.",
            font: "Calibri",
            size: 20,
            color: "A8DADC",
          }),
        ],
      }),
      new Paragraph({
        alignment: AlignmentType.CENTER,
        spacing: { before: 60 },
        children: [
          new TextRun({
            text: "Norwegian Escape  ·  Sept 26 – Oct 12, 2026  ·  New York → Barcelona",
            font: "Calibri",
            size: 16,
            color: GOLD,
          }),
        ],
      }),
    ]),
  ];

  const finalDoc = new Document({
    styles: {
      default: {
        document: {
          run: { font: "Calibri", size: 22, color: NAVY },
        },
      },
    },
    numbering: {
      config: [
        {
          reference: "bullets",
          levels: [
            {
              level: 0,
              format: LevelFormat.BULLET,
              text: "•",
              alignment: AlignmentType.LEFT,
              style: {
                paragraph: { indent: { left: 360, hanging: 180 } },
              },
            },
          ],
        },
        {
          reference: "checks",
          levels: [
            {
              level: 0,
              format: LevelFormat.BULLET,
              text: "☐",
              alignment: AlignmentType.LEFT,
              style: {
                paragraph: { indent: { left: 360, hanging: 220 } },
              },
            },
          ],
        },
      ],
    },
    sections: [
      {
        properties: {
          page: {
            size: { width: PAGE_W, height: PAGE_H },
            margin: {
              top: 900,
              right: MARGIN_LR,
              bottom: 900,
              left: MARGIN_LR,
            },
          },
        },
        headers: {
          default: new Header({
            children: [
              new Paragraph({
                border: {
                  bottom: {
                    style: BorderStyle.SINGLE,
                    size: 8,
                    color: TEAL,
                    space: 6,
                  },
                },
                tabStops: [{ type: "right", position: CONTENT_W }],
                children: [
                  new TextRun({
                    text: "Our Trip App  ·  Feature ideas for Jill",
                    font: "Calibri",
                    size: 16,
                    color: TEAL,
                    bold: true,
                  }),
                  new TextRun({ text: "\t" }),
                  new TextRun({
                    text: "Draft for review — not built yet",
                    font: "Calibri",
                    size: 16,
                    color: MUTED,
                    italics: true,
                  }),
                ],
              }),
            ],
          }),
        },
        footers: {
          default: new Footer({
            children: [
              new Paragraph({
                border: {
                  top: {
                    style: BorderStyle.SINGLE,
                    size: 6,
                    color: LINE,
                    space: 6,
                  },
                },
                tabStops: [{ type: "right", position: CONTENT_W }],
                children: [
                  new TextRun({
                    text: "Kelby & Jill  ·  Escape 2026",
                    font: "Calibri",
                    size: 15,
                    color: MUTED,
                  }),
                  new TextRun({ text: "\t" }),
                  new TextRun({
                    text: "Page ",
                    font: "Calibri",
                    size: 15,
                    color: MUTED,
                  }),
                  new TextRun({
                    children: [PageNumber.CURRENT],
                    font: "Calibri",
                    size: 15,
                    color: MUTED,
                  }),
                ],
              }),
            ],
          }),
        },
        children,
      },
    ],
  });

  const buffer = await Packer.toBuffer(finalDoc);
  fs.writeFileSync(OUT, buffer);
  console.log("Wrote", OUT, buffer.length, "bytes");
}

main().catch((e) => {
  console.error(e);
  process.exit(1);
});
