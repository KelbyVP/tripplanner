/// <reference path="../pb_data/types.d.ts" />
/**
 * memories (T4), albums (T1), album_media (T1), share_proposals (T4).
 */
migrate((app) => {
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const days = app.findCollectionByNameOrId("days")
  const devices = app.findCollectionByNameOrId("devices")

  const T1 = {
    listRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    viewRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    createRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
    deleteRule: '@request.auth.id != "" && scope.editors.id ?= @request.auth.id',
  }
  const T4 = {
    listRule: '@request.auth.id != "" && created_by = @request.auth.id',
    viewRule: '@request.auth.id != "" && created_by = @request.auth.id',
    createRule: '@request.auth.id != "" && scope.members.id ?= @request.auth.id',
    updateRule: '@request.auth.id != "" && created_by = @request.auth.id',
    deleteRule: '@request.auth.id != "" && created_by = @request.auth.id',
  }

  const memories = new Collection({
    type: "base",
    name: "memories",
    ...T4,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "day",
        collectionId: days.id,
        maxSelect: 1,
        required: false,
      },
      {
        type: "select",
        name: "kind",
        required: true,
        maxSelect: 1,
        values: ["photo", "voice", "note", "video"],
      },
      {
        type: "file",
        name: "media",
        required: false,
        maxSelect: 1,
        maxSize: 52428800,
        // Protected: download requires a token that satisfies viewRule (T4).
        protected: true,
        mimeTypes: [
          "image/jpeg",
          "image/png",
          "image/webp",
          "audio/mpeg",
          "audio/mp4",
          "audio/wav",
          "video/mp4",
        ],
      },
      { type: "json", name: "coords", required: false },
      { type: "text", name: "captured_at", required: false, max: 40 },
      {
        type: "relation",
        name: "device",
        collectionId: devices.id,
        maxSelect: 1,
        required: false,
      },
      { type: "text", name: "ship_time", required: false, max: 40 },
      { type: "text", name: "caption", required: false, max: 500 },
      // Promotion copy points at the original personal-scope row.
      { type: "text", name: "source_memory", required: false, max: 32 },
    ],
  })
  app.save(memories)

  // Self-relation for source_memory as proper relation.
  try {
    memories.fields.removeByName("source_memory")
  } catch {}
  memories.fields.add(new RelationField({
    name: "source_memory",
    collectionId: memories.id,
    maxSelect: 1,
    required: false,
  }))
  app.save(memories)

  const albums = new Collection({
    type: "base",
    name: "albums",
    ...T1,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      { type: "text", name: "audience_label", required: true, max: 120 },
      { type: "json", name: "chapters", required: false },
    ],
  })
  app.save(albums)

  const albumMedia = new Collection({
    type: "base",
    name: "album_media",
    ...T1,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "album",
        collectionId: albums.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "memory",
        collectionId: memories.id,
        maxSelect: 1,
        required: true,
      },
    ],
  })
  app.save(albumMedia)

  const shareProposals = new Collection({
    type: "base",
    name: "share_proposals",
    ...T4,
    fields: [
      {
        type: "relation",
        name: "scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "created_by",
        collectionId: users.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "memory",
        collectionId: memories.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "relation",
        name: "target_scope",
        collectionId: scopes.id,
        maxSelect: 1,
        required: true,
      },
      {
        type: "select",
        name: "status",
        required: true,
        maxSelect: 1,
        values: ["pending", "approved", "rejected", "revoked"],
      },
    ],
  })
  app.save(shareProposals)
}, (app) => {
  for (const name of ["share_proposals", "album_media", "albums", "memories"]) {
    try { app.delete(app.findCollectionByNameOrId(name)) } catch {}
  }
})
