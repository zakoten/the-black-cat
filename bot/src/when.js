// when.js
// Turns the "when" text of /task add into a protocol task (docs/protocollo-mqtt.md).
//
// Examples:
//   "every day"            -> { type: "daily" }
//   "weekdays"             -> { type: "weekdays", days: [1,2,3,4,5] }
//   "mon wed fri"          -> { type: "weekdays", days: [1,3,5] }   (also Italian lun mer ven)
//   "3/12"                 -> { type: "once", date: "2026-12-03" }  (day/month, Italian style)
//   "3/12, 10/12, 24/12"   -> { type: "dates", dates: [...] }
//   "2026-12-03"           -> { type: "once", date: "2026-12-03" }
// Without a year: the next time that date comes (today included).

const DAYS = {
  sun: 0, sunday: 0, dom: 0, domenica: 0,
  mon: 1, monday: 1, lun: 1, lunedi: 1,
  tue: 2, tuesday: 2, mar: 2, martedi: 2,
  wed: 3, wednesday: 3, mer: 3, mercoledi: 3,
  thu: 4, thursday: 4, gio: 4, giovedi: 4,
  fri: 5, friday: 5, ven: 5, venerdi: 5,
  sat: 6, saturday: 6, sab: 6, sabato: 6,
};

export const WHEN_HELP =
  'Use "every day", "weekdays", "weekends", day names like "mon wed fri", ' +
  'or dates like "3/12" or "3/12, 10/12" (day/month, up to 8).';

const pad = (n) => String(n).padStart(2, "0");

// The "logical day" in Italy: changes at 4:00 (as on the device)
export function romeLogicalToday(now = new Date()) {
  const t = new Date(now.getTime() - 4 * 3600 * 1000);
  const parts = new Intl.DateTimeFormat("en-CA", { timeZone: "Europe/Rome", year: "numeric", month: "2-digit", day: "2-digit" })
    .formatToParts(t);
  const get = (k) => parts.find((p) => p.type === k).value;
  return `${get("year")}-${get("month")}-${get("day")}`;
}

function validDate(y, m, d) {
  const t = new Date(Date.UTC(y, m - 1, d));
  return t.getUTCFullYear() === y && t.getUTCMonth() === m - 1 && t.getUTCDate() === d;
}

function parseDate(tok, today) {
  let y, m, d, m2;
  if ((m2 = tok.match(/^(\d{4})-(\d{1,2})-(\d{1,2})$/))) [y, m, d] = [+m2[1], +m2[2], +m2[3]];
  else if ((m2 = tok.match(/^(\d{1,2})[/.](\d{1,2})(?:[/.](\d{2}|\d{4}))?$/))) {
    [d, m] = [+m2[1], +m2[2]];
    if (m2[3]) y = m2[3].length === 2 ? 2000 + +m2[3] : +m2[3];
  } else return null;
  if (y === undefined) {
    y = +today.slice(0, 4);
    if (`${y}-${pad(m)}-${pad(d)}` < today) y++;      // already passed this year: next year
  }
  if (!validDate(y, m, d)) return null;
  return `${y}-${pad(m)}-${pad(d)}`;
}

// Returns { task } or { error }
export function parseWhen(text, today = romeLogicalToday()) {
  const s = (text || "").toLowerCase().normalize("NFD").replace(/[̀-ͯ]/g, "").trim();
  if (!s) return { error: WHEN_HELP };
  if (/^(every ?day|daily|each day|ogni giorno|tutti i giorni)$/.test(s)) return { task: { type: "daily" } };
  if (/^(weekdays|workdays|feriali)$/.test(s)) return { task: { type: "weekdays", days: [1, 2, 3, 4, 5] } };
  if (/^(weekends?|weekend)$/.test(s)) return { task: { type: "weekdays", days: [0, 6] } };

  const toks = s.split(/[\s,;]+|\band\b|\be\b/).map((t) => t.trim()).filter(Boolean);
  if (toks.every((t) => t in DAYS)) {
    const days = [...new Set(toks.map((t) => DAYS[t]))].sort((a, b) => a - b);
    return { task: { type: "weekdays", days } };
  }
  const dates = toks.map((t) => parseDate(t, today));
  const bad = toks.find((t, i) => !dates[i]);
  if (bad) return { error: `I don't understand "${bad}". ${WHEN_HELP}` };
  const uniq = [...new Set(dates)].sort();
  if (uniq.some((d) => d < today)) return { error: "That date is in the past." };
  if (uniq.length > 8) return { error: "At most 8 dates per task." };
  if (uniq.length === 1) return { task: { type: "once", date: uniq[0] } };
  return { task: { type: "dates", dates: uniq } };
}
