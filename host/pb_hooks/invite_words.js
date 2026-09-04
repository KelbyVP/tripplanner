/// <reference path="../pb_data/types.d.ts" />
/**
 * The wordlist an invite code is drawn from (TDD 6.4.14, D13, D25).
 *
 * WHAT THIS IS AND IS NOT. tdd-01-architecture.md says "four EFF short words".
 * The EFF short wordlist is not in this tree and this machine has no route to
 * fetch it, so the list below is 128 short, unambiguous English words written
 * here rather than the EFF file. It is named as a substitute rather than passed
 * off as the original: replace this array with the EFF short list when it is
 * available and nothing else changes, because `invite_lib.mintCode` takes the
 * list as an argument.
 *
 * 128 words, four of them, is 268 million codes. Design principle 5 and D11 put
 * that on the right side of the line: an invite is single-use, never expires,
 * and defends against a person typing the wrong code by mistake, not against
 * somebody enumerating a namespace. The code proves the device and grants no
 * scope by itself (contract 7.5), so guessing one wins nothing on its own.
 *
 * Every word is 3-6 letters, lower case, and no two differ by one letter in a
 * way a person would mishear when reading a code aloud over a phone.
 */
var INVITE_WORDS = [
  "acorn", "amber", "anchor", "apple", "arch", "atlas",
  "bacon", "badge", "bagel", "beach", "bench", "birch", "blend", "bloom",
  "board", "brave", "brick", "brush", "cabin", "cable", "camel", "candy",
  "canoe", "cargo", "cedar", "chalk", "charm", "chess", "cider", "cliff",
  "cloud", "clove", "coast", "cocoa", "comet", "coral", "crane", "crest",
  "crown", "daisy", "dawn", "delta", "diner", "ditch", "dock", "dough",
  "dream", "drift", "eagle", "east", "ember", "fable", "fern", "field",
  "flame", "flint", "flute", "forge", "fox", "frost", "glade", "globe",
  "grape", "grove", "harbor", "haven", "hazel", "hedge", "hill", "honey",
  "ivory", "jetty", "jolly", "kayak", "kettle", "lamp", "lark", "ledge",
  "lemon", "lilac", "linen", "lodge", "lunar", "maple", "marsh", "mango",
  "meadow", "melon", "mint", "moss", "north", "oasis", "olive", "onyx",
  "orbit", "otter", "pearl", "penny", "pilot", "pine", "plaza", "polar",
  "pond", "quartz", "quilt", "raven", "reef", "river", "robin", "rope",
  "sable", "salt", "sandy", "shore", "sled", "solar", "south", "spice",
  "stone", "storm", "sugar", "tide", "torch", "trail", "tulip", "vine",
  "west", "wheat",
]

module.exports = { INVITE_WORDS: INVITE_WORDS }
