# TP-2 Implementation (Wave stage 5) — Port emergency sheet QML

## Status: IN PROGRESS

I reviewed `travel-spec-brief23-tp2.md` (the execute-ready plan) and
`02-spec-review-r1.md` (the adversarial review). The review's only real MAJOR
finding is that the plan mis-measured the test harness: `client/tests/qml/`
**exists** with 10 tests and `tp_add_qml_test(tst_qml_client ...)` globs the
directory, so a new `tst_port_emergency_sheet.qml` needs **no CMakeLists
change**. The other two MAJORs (registration gap, serial TP-1 dependency) are
"correctly handled — no plan change required". So **no majors remain that block
coding**; the one real finding has a trivial, pre-approved fix. Proceeding.

Base = `tp-1-viewmodel-phrases` (has the ViewModel + 10-port phrase data), per
the task's override of origin/master. Serial dependency satisfied by basing on
that branch. Scope: sheet only, offline, no fake diary.

Evidence of prior work, cleanly verified (no tool call beyond this write).

Now creating the TP-2 branch and reading the sheet's context.

<｜DSML｜tool_calls>
<｜DSML｜invoke name="todowrite">
<｜DSML｜parameter name="todos" string="false">[{"content": "Verify branch state & base on tp-1-viewmodel-phrases", "status": "in_progress", "priority": "high"}, {"content": "Write failing test tst_port_emergency_sheet.qml in client/tests/qml/", "status": "pending", "priority": "high"}, {"content": "Register ViewModel as QML singleton (QML_NAMED_ELEMENT + create factory, CMakeLists)", "status": "pending", "priority": "high"}, {"content": "Implement PortEmergencySheet.qml + PhraseCardDelegate.qml", "status": "pending", "priority": "high"}, {"content": "Build & run tests green", "status": "pending", "priority": "high"}, {"content": "Commit on TP-2 branch, summarize 05-implement.md", "status": "pending", "priority": "high"}]