// Tests for the "when" text of /task add.  Usage: node test/when.test.js
import assert from "node:assert/strict";
import { parseWhen, romeLogicalToday } from "../src/when.js";

const today = "2026-11-21";
const ok = (text) => parseWhen(text, today).task;

assert.deepEqual(ok("every day"), { type: "daily" });
assert.deepEqual(ok("Ogni giorno"), { type: "daily" });
assert.deepEqual(ok("weekdays"), { type: "weekdays", days: [1, 2, 3, 4, 5] });
assert.deepEqual(ok("weekends"), { type: "weekdays", days: [0, 6] });
assert.deepEqual(ok("mon wed fri"), { type: "weekdays", days: [1, 3, 5] });
assert.deepEqual(ok("lun, mer e ven"), { type: "weekdays", days: [1, 3, 5] });
assert.deepEqual(ok("Sabato"), { type: "weekdays", days: [6] });
assert.deepEqual(ok("3/12"), { type: "once", date: "2026-12-03" });
assert.deepEqual(ok("21/11"), { type: "once", date: "2026-11-21" });          // today is fine
assert.deepEqual(ok("20/11"), { type: "once", date: "2027-11-20" });          // passed: next year
assert.deepEqual(ok("2026-12-03"), { type: "once", date: "2026-12-03" });
assert.deepEqual(ok("10/12, 3/12 24.12"), { type: "dates", dates: ["2026-12-03", "2026-12-10", "2026-12-24"] });
assert.deepEqual(ok("3/12/27"), { type: "once", date: "2027-12-03" });

assert.match(parseWhen("31/2", today).error, /don't understand "31\/2"/);
assert.match(parseWhen("tomorrow", today).error, /don't understand/);
assert.match(parseWhen("2026-01-01", today).error, /past/);
assert.match(parseWhen("1/12 2/12 3/12 4/12 5/12 6/12 7/12 8/12 9/12", today).error, /At most 8/);
assert.match(parseWhen("", today).error, /every day/);

// The Italian logical day changes at 4:00 (Rome time, not UTC)
assert.equal(romeLogicalToday(new Date("2026-11-21T02:30:00Z")), "2026-11-20");   // 3:30 in Rome
assert.equal(romeLogicalToday(new Date("2026-11-21T03:30:00Z")), "2026-11-21");   // 4:30 in Rome
assert.equal(romeLogicalToday(new Date("2026-07-01T01:30:00Z")), "2026-06-30");   // 3:30 daylight saving time

console.log("when: all tests passed");
