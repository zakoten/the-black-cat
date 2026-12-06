// Tests for the web page rules.  Run:  node web/protocol.test.js
const assert = require("node:assert/strict");
const P = require("./protocol.js");

let n = 0;
function test(name, fn) { fn(); n++; console.log("ok  " + name); }

const daily = (id, title = "Task " + id) => ({ id, title, type: "daily" });

test("day of the week", () => {
  assert.equal(P.weekdayOf("2026-11-18"), 3);   // Wednesday
  assert.equal(P.weekdayOf("2026-12-17"), 4);   // Thursday
});

test("the 4:00 day", () => {
  assert.equal(P.logicalToday(new Date(2026, 10, 19, 3, 59)), "2026-11-18");
  assert.equal(P.logicalToday(new Date(2026, 10, 19, 4, 0)), "2026-11-19");
});

test("5 tasks a day are fine, 6 are not", () => {
  const five = [1, 2, 3, 4, 5].map((i) => daily(i));
  assert.deepEqual(P.validateTasks(five), []);
  const six = five.concat([{ id: 6, title: "Gym", type: "weekdays", days: [1] }]);
  assert.match(P.validateTasks(six).join(" "), /Too many tasks on Mondays \(6\)/);
  const sixDaily = [1, 2, 3, 4, 5, 6].map((i) => daily(i));
  assert.deepEqual(P.validateTasks(sixDaily), ["Too many tasks on Mon, Tue, Wed, Thu, Fri, Sat, Sun. Max 5 per day."]);
});

test("a one-off counts only on its day", () => {
  const tasks = [1, 2, 3, 4, 5].map((i) => daily(i)).concat([{ id: 6, title: "Dentist", type: "once", date: "2026-12-03" }]);
  assert.match(P.validateTasks(tasks).join(" "), /Too many tasks on Dec 3 \(6\)/);
  const ok = [1, 2, 3, 4].map((i) => daily(i)).concat([{ id: 6, title: "Dentist", type: "once", date: "2026-12-03" }]);
  assert.deepEqual(P.validateTasks(ok), []);
});

test("titles: empty, long, accents", () => {
  assert.match(P.validateTasks([daily(1, "")]).join(" "), /needs a name/);
  assert.match(P.validateTasks([daily(1, "x".repeat(32))]).join(" "), /too long/);
  assert.match(P.validateTasks([daily(1, "Caffè")]).join(" "), /plain letters/);
  assert.deepEqual(P.validateTasks([daily(1, "x".repeat(31))]), []);
});

test("characters added by phones", () => {
  assert.equal(P.toPlain("I\u2019m \u201Chappy\u201D\u2026"), 'I\'m "happy"...');
  assert.equal(P.toPlain("you \u2014 me \u2013 us"), "you - me - us");
  assert.equal(P.toPlain("a\u00A0b\tc\u200Bd"), "a b cd");
  assert.equal(P.toPlain("one\r\ntwo\rthree\nfour"), "one\ntwo\nthree\nfour");
  assert.equal(P.toPlain("Caff\u00E8"), "Caff\u00E8");            // accents are not touched
  for (let c = 0x20; c < 0x7F; c++) assert.equal(P.toPlain(String.fromCharCode(c)), String.fromCharCode(c));
  assert.deepEqual(P.validateTasks([daily(1, P.toPlain("Don\u2019t forget"))]), []);
});

test("version name", () => {
  assert.equal(P.fwName(5), "5");
  assert.equal(P.fwName(6), "6");
  assert.equal(P.fwName(601), "6.1");
  assert.equal(P.fwName(612), "6.12");
  assert.equal(P.fwName(700), "7");
});

test("December 17 letter", () => {
  assert.equal(P.letterError(""), "");                           // empty = letter removed
  assert.equal(P.letterError("Happy anniversary!\n\nI love you."), "");
  assert.equal(P.letterError("x".repeat(280)), "");
  assert.match(P.letterError("x".repeat(281)), /too long: 281 of 280/);
  assert.equal(P.letterError("perch\u00E9 s\u00EC \u2764 perch\u00E9"), "The letter can't show these yet: \u00E9 \u00EC \u2764");
  assert.equal(P.letterError("\u{1F600}"), "The letter can't show these yet: \u{1F600}");   // whole, not half
});

test("at most 12 tasks defined", () => {
  const tasks = Array.from({ length: 13 }, (_, i) => ({ id: i + 1, title: "T", type: "once", date: `2026-12-${String(i + 1).padStart(2, "0")}` }));
  assert.match(P.validateTasks(tasks).join(" "), /at most 12/);
});

test("day labels", () => {
  assert.equal(P.scheduleLabel({ type: "weekdays", days: [5, 1, 2, 3, 4] }), "Weekdays");
  assert.equal(P.scheduleLabel({ type: "weekdays", days: [0, 1, 3] }), "Mon, Wed, Sun");
  assert.equal(P.scheduleLabel({ type: "once", date: "2026-12-17" }), "Dec 17");
  assert.equal(P.scheduleLabel({ type: "dates", dates: ["2026-12-10", "2026-12-03"] }), "Dec 3, Dec 10");
  assert.equal(P.scheduleLabel({ type: "dates", dates: ["2026-12-01", "2026-12-02", "2026-12-03", "2026-12-04"] }), "Dec 1, Dec 2, Dec 3 +1");

  // Tasks on several dates
  const dentist = { id: 9, title: "Dentist", type: "dates", dates: ["2026-12-03", "2026-12-10"] };
  assert.equal(P.appliesOn(dentist, "2026-12-03"), true);
  assert.equal(P.appliesOn(dentist, "2026-12-04"), false);
  assert.deepEqual(P.validateTasks([{ ...dentist, dates: [] }]), ['"Dentist": pick at least one date.']);
  const nine = Array.from({ length: 9 }, (_, i) => `2026-12-${String(i + 1).padStart(2, "0")}`);
  assert.deepEqual(P.validateTasks([{ ...dentist, dates: nine }]), ['"Dentist": at most 8 dates.']);
  // 5 tasks every day + one more on December 10: too many that day
  const fiveDaily = [1, 2, 3, 4, 5].map((i) => ({ id: i, title: `T${i}`, type: "daily" }));
  assert.deepEqual(P.validateTasks(fiveDaily.concat(dentist)), ["Too many tasks on Dec 3 (6). Max 5 per day.", "Too many tasks on Dec 10 (6). Max 5 per day."]);
});

test("level curve same as the firmware", () => {
  assert.deepEqual(P.levelInfo(0), { level: 1, inLevel: 0, cost: 200 });
  assert.deepEqual(P.levelInfo(3000), { level: 2, inLevel: 100, cost: 220 });
  assert.equal(P.levelInfo(1e9).level, 100);
});

test("new ids never reused", () => {
  assert.equal(P.nextTaskId([daily(3), daily(7)]), 8);
  assert.equal(P.nextTaskId([], [12]), 13);
});

console.log(`\n${n} test ok`);
