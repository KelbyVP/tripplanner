/// <reference path="../pb_data/types.d.ts" />
/**
 * Brief 04: cash planner fields on cash_plans and expenses.
 * No new collections. Collection count stays 30.
 */
migrate((app) => {
  const cashPlans = app.findCollectionByNameOrId("cash_plans")
  cashPlans.fields.add(new NumberField({
    name: "party_size",
    required: false,
  }))
  cashPlans.fields.add(new JSONField({
    name: "lines",
    required: false,
  }))
  cashPlans.fields.add(new JSONField({
    name: "guidance",
    required: false,
  }))
  cashPlans.fields.add(new TextField({
    name: "pack_version",
    required: false,
    max: 32,
  }))
  cashPlans.fields.add(new SelectField({
    name: "status",
    required: false,
    maxSelect: 1,
    values: ["draft", "active", "reconciled"],
  }))
  cashPlans.fields.add(new BoolField({
    name: "user_edited",
    required: false,
  }))
  cashPlans.fields.add(new NumberField({
    name: "actual_amount",
    required: false,
  }))
  cashPlans.fields.add(new TextField({
    name: "notes",
    required: false,
    max: 400,
  }))
  app.save(cashPlans)

  const expenses = app.findCollectionByNameOrId("expenses")
  expenses.fields.add(new SelectField({
    name: "payment_method",
    required: false,
    maxSelect: 1,
    values: ["cash", "card", "other"],
  }))
  expenses.fields.add(new TextField({
    name: "country",
    required: false,
    max: 80,
  }))
  app.save(expenses)
}, (app) => {
  const cashPlans = app.findCollectionByNameOrId("cash_plans")
  const planDrop = [
    "party_size",
    "lines",
    "guidance",
    "pack_version",
    "status",
    "user_edited",
    "actual_amount",
    "notes",
  ]
  for (let i = 0; i < planDrop.length; i++) {
    try {
      cashPlans.fields.removeByName(planDrop[i])
    } catch (e) {
      /* field may not exist */
    }
  }
  app.save(cashPlans)

  const expenses = app.findCollectionByNameOrId("expenses")
  try {
    expenses.fields.removeByName("payment_method")
  } catch (e) {}
  try {
    expenses.fields.removeByName("country")
  } catch (e) {}
  app.save(expenses)
})
