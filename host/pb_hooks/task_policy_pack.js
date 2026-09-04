/**
 * Task-source policy pack twin (TDD step 2b.5, gap S34).
 * Keep in sync with kit/data/task_policy/packs/2026.09.1.json via host/tools/sync-task-policy.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "observed_on": "2026-09-03",
  "note": "Concern-key namespaces and the policy each carries (TDD step 2b.5, gap S34). Three literals in three files decided three policies: task_cutover_lib keyed a scope rule on the substring ':cash_order', reminders_util keyed a document write on the prefix 'watch:', and reminders_lib decided a notice source from 'entry:'. Nothing named the set. A namespace is a row here now.",
  "default_source": "trip",
  "policies": [
    {
      "id": "watch",
      "match": "prefix",
      "token": "watch:",
      "source": "",
      "stamps_document_on_confirm": true,
      "scope_bound": false,
      "why": "A standing document watch. Confirming one stamps documents.last_confirmed_on, which is why this namespace and no other may write a document. The source is left empty because reminders_lib builds these notices with an explicit source of its own."
    },
    {
      "id": "entry",
      "match": "prefix",
      "token": "entry:",
      "source": "entry",
      "stamps_document_on_confirm": false,
      "scope_bound": false,
      "why": "An entry-requirement prompt. Never stamps a document: entry checks are a checklist, not evidence that a document was seen."
    },
    {
      "id": "trip",
      "match": "prefix",
      "token": "trip:",
      "source": "trip",
      "stamps_document_on_confirm": false,
      "scope_bound": false,
      "why": "A trip-level prompt: check-in, card notice, packing, cash order."
    },
    {
      "id": "cash_order",
      "match": "contains",
      "token": ":cash_order",
      "source": "",
      "stamps_document_on_confirm": false,
      "scope_bound": true,
      "why": "The one amount-bearing namespace. concern_key is unique and scope is immutable after create, so moving a cash order to another scope is delete-then-create rather than an update. Matched as a substring, not a prefix, because the key is trip:<id>:cash_order."
    }
  ]
}
