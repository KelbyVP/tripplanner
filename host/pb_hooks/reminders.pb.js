/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 02: daily reminder evaluation + task upsert.
 * Delivery is host/tools/deliver-notices.mjs (Node + FCM). This file only evaluates.
 */

/**
 * I/O lives in reminders_eval_io.js and is required inside the cron
 * callback (JSVM does not close over outer file helpers). It is a lib on
 * purpose: a *.pb.js is executed by PocketBase as a plain script with no
 * `module` defined, so an entry script cannot export - the 2026-08-25 boot
 * proved it with a ReferenceError at the old reminders_eval.pb.js:361.
 */
cronAdd("reminder-eval-daily", "15 6 * * *", () => {
  try {
    var eng = require(`${__hooks}/reminders_eval_io.js`)
    eng.runEvaluation($app)
  } catch (err) {
    console.log("reminders: cron failed: " + err)
    // Fail closed: a swallowed raise looks like a successful empty run.
    throw err
  }
})
