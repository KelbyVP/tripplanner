/// <reference path="../pb_data/types.d.ts" />
/**
 * The four Phase 1 routes (TDD steps 1.7, 1.8, 1.14, 1.17).
 *
 * Registration only. Every body lives in routes_lib.js, because a `.pb.js` runs
 * in the JSVM where the coverage gate cannot reach it (C9, step 2.3), and
 * because PocketBase runs each handler in a fresh runtime - a binding declared
 * at this file's top level is simply not defined when the handler executes.
 *
 * access-control-contract.md 7.5 names these as the bypasses they are: a route
 * writes with server privilege, and every such bypass is listed there and
 * nowhere else. `POST /api/tp/register` is deliberately unauthenticated - the
 * device holds no token yet, which is the whole reason T7's createRule is null.
 * The other three refuse an anonymous caller in their own bodies.
 */

routerAdd("POST", "/api/tp/invite", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).postInvite(e)
})

routerAdd("POST", "/api/tp/register", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).postRegister(e)
})

routerAdd("POST", "/api/tp/sync/push", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).postSyncPush(e)
})

routerAdd("GET", "/api/tp/sync/pull", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).getSyncPull(e)
})

routerAdd("GET", "/api/tp/reference", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).getReference(e)
})

routerAdd("POST", "/api/tp/intown/commit", (e) => {
  return require(`${__hooks}/routes/intown_route_lib.js`).postCommit(e)
})

routerAdd("POST", "/api/tp/ask", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).postAsk(e)
})

routerAdd("POST", "/api/tp/journal/draft", (e) => {
  return require(`${__hooks}/routes/routes_lib.js`).postJournalDraft(e)
})

