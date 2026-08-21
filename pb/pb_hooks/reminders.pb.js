/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 02: daily reminder evaluation + task upsert.
 * Delivery is tools/deliver-notices.mjs (Node + FCM). This file only evaluates.
 */

/**
 * All helpers live in reminders_eval_lib.js and are required inside the cron
 * callback (JSVM does not close over outer file helpers).
 */
cronAdd("reminder-eval-daily", "15 6 * * *", () => {
  try {
    var eng = require(`${__hooks}/reminders_eval_lib.js`)
    eng.runEvaluation($app)
  } catch (err) {
    console.log("reminders: cron failed: " + err)
    // Fail closed: a swallowed raise looks like a successful empty run.
    throw err
  }
})
