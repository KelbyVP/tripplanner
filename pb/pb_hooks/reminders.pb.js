/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 02: daily reminder evaluation + task upsert.
 * Delivery is tools/deliver-notices.mjs (Node + FCM). This file only evaluates.
 */

/**
 * Wired I/O lives in reminders_eval.pb.js and is required inside the cron
 * callback (JSVM does not close over outer file helpers).
 */
cronAdd("reminder-eval-daily", "15 6 * * *", () => {
  var eng = require(`${__hooks}/reminders_eval.pb.js`)
  eng.runDailyEvaluation($app)
})
