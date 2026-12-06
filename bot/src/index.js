// index.js
// The Black Cat Discord bot, on Cloudflare Workers (free plan).
//
// Discord sends every "/..." command to this Worker with a signed HTTP request.
// The Worker checks the signature, replies right away "thinking" and meanwhile, in the background,
// reads and writes on the MQTT broker (the same topics as the web page: docs/protocollo-mqtt.md).
//
// KV (Cloudflare database, 1,000 free writes a day) is used only for:
//   count:<UTC date>   commands of the day (cap DAILY_LIMIT)            1 write per command
//   count:<date>:<id>  commands of the day for one account (USER_DAILY_LIMIT) 1 write per command
//   user:<discord id>  which profile that Discord account is linked to  1 write per /link
//   seen:<topic>       that list already exists on the broker (see readList) 1 write per list
//   backup:<day>       nightly copy of tasks and progress, kept 90 days 1 write per night
//
// Linking an account (no password goes through the bot):
//   1. on the web page, in your own profile, "Link Discord" creates a 6-digit code
//      and publishes it on gad/v1/link/<profile> (valid for 10 minutes)
//   2. su Discord: /link code:123456
//   3. the bot looks for that code among gad/v1/link/+ and remembers "this Discord = that profile"

import { Mqtt } from "./mqtt.js";
import { parseWhen, romeLogicalToday } from "./when.js";
import P from "../../web/protocol.js";

const DAILY_LIMIT = 250;
const USER_DAILY_LIMIT = 40;        // for each Discord account
const LINK_TTL_S = 600;
const ROOT = "gad/v1";
const EPHEMERAL = 64;                // replies visible only to whoever wrote the command

// ---------------------------------------------------------------------------
// Discord
// ---------------------------------------------------------------------------
const hex = (s) => new Uint8Array(s.match(/../g).map((b) => parseInt(b, 16)));

const MAX_AGE_S = 5 * 60;           // a signed request older than 5 minutes is not valid (replay)

async function verify(request, body, publicKey) {
  const sig = request.headers.get("X-Signature-Ed25519");
  const ts = request.headers.get("X-Signature-Timestamp");
  if (!sig || !ts) return false;
  if (!/^[0-9a-f]{128}$/i.test(sig) || !/^\d{1,12}$/.test(ts)) return false;
  if (Math.abs(Date.now() / 1000 - Number(ts)) > MAX_AGE_S) return false;
  try {
    const key = await crypto.subtle.importKey("raw", hex(publicKey), { name: "Ed25519" }, false, ["verify"]);
    return await crypto.subtle.verify("Ed25519", key, hex(sig), new TextEncoder().encode(ts + body));
  } catch {
    return false;
  }
}

const json = (obj, status = 200) => new Response(JSON.stringify(obj), { status, headers: { "Content-Type": "application/json" } });

async function followUp(env, token, content) {
  await fetch(`https://discord.com/api/v10/webhooks/${env.DISCORD_APP_ID}/${token}/messages/@original`, {
    method: "PATCH",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ content: content.slice(0, 1900), allowed_mentions: { parse: [] } }),
  });
}

function options(data) {
  // /task add title:.. when:..  ->  { sub: "add", title: "..", when: ".." }
  const out = {};
  let opts = data.options || [];
  if (opts.length && opts[0].type === 1) { out.sub = opts[0].name; opts = opts[0].options || []; }
  for (const o of opts) out[o.name] = o.value;
  return out;
}

// ---------------------------------------------------------------------------
// Broker
// ---------------------------------------------------------------------------
async function broker(env) {
  return Mqtt.connect({
    url: env.MQTT_URL,
    username: env.MQTT_USER,
    password: env.MQTT_PASS,
    clientId: `gad-bot-${crypto.randomUUID().slice(0, 8)}`,
  });
}

const parse = (text) => { try { return JSON.parse(text); } catch { return null; } };
const topic = (dev, name) => `${ROOT}/dev/${dev}/${name}`;

// Profile -> device (from the config published by the admin)
async function myDevice(mq, user) {
  const got = await mq.read([`${ROOT}/config`]);
  const config = parse(got.get(`${ROOT}/config`)) || {};
  const dev = (config.devices || []).find((d) => d.user === user);
  const pair = (config.pairs || []).find((p) => dev && p.includes(dev.id));
  return { config, dev, partner: pair ? pair.find((x) => x !== dev.id) : null };
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------
async function cmdLink(env, mq, discordId, opt) {
  const code = String(opt.code || "").trim();
  if (!/^\d{6}$/.test(code)) return "The code has 6 digits. Get one on the web page: Profile > Link Discord.";
  const got = await mq.read([`${ROOT}/link/+`], 1500);
  const now = Math.floor(Date.now() / 1000);
  for (const [t, text] of got) {
    const doc = parse(text);
    if (!doc || doc.code !== code || now - (doc.at || 0) > LINK_TTL_S) continue;
    const user = t.split("/").pop();
    await env.KV.put(`user:${discordId}`, user);
    await mq.publish(t, "");                         // code used: we delete it
    return `Linked! This Discord account now controls **${user}**.`;
  }
  return "Code not found or expired. Create a new one on the web page and try again within 10 minutes.";
}

async function cmdUnlink(env, discordId) {
  await env.KV.delete(`user:${discordId}`);
  return "Unlinked. The bot won't accept your commands until you /link again.";
}

// Reads a list (tasks, words, gestures) that the bot then rewrites whole. If the broker does not send it
// in time we do NOT start from an empty list: the real one would be lost.
// - tasks: always exists (the admin creates it when saving the configuration), so if it does not arrive it is an error.
// - words and gestures: the first time they may not exist yet; after seeing them once we
//   remember it in KV (seen:<topic>) and from then on "not arrived" is an error.
//   If one of these lists is deleted on purpose on the broker, seen:<topic> must be deleted too.
async function readList(env, mq, t, empty, { alwaysExists = false } = {}) {
  const got = await mq.read([t], 3000);
  if (mq.received(t)) {
    if (!alwaysExists) await rememberSeen(env, t);
    return parse(got.get(t)) || empty;
  }
  if (alwaysExists || (await env.KV.get(`seen:${t}`))) throw new Error("list not delivered in time");
  return empty;
}

async function rememberSeen(env, t) {
  if (!(await env.KV.get(`seen:${t}`))) await env.KV.put(`seen:${t}`, "1");
}

async function loadTasks(env, mq, dev) {
  return readList(env, mq, topic(dev.id, "tasks"), { v: 1, rev: 0, last_id: 0, tasks: [] }, { alwaysExists: true });
}

async function saveTasks(mq, dev, old, tasks) {
  const lastId = Math.max(old.last_id || 0, ...tasks.map((x) => x.id), 0);
  const doc = { v: 1, rev: (old.rev || 0) + 1, last_id: lastId, tasks };
  await mq.publish(topic(dev.id, "tasks"), JSON.stringify(doc));
}

async function cmdTask(env, mq, user, opt) {
  const { dev } = await myDevice(mq, user);
  if (!dev) return "Your profile has no device yet.";
  const doc = await loadTasks(env, mq, dev);
  const tasks = doc.tasks || [];

  if (opt.sub === "list") {
    if (!tasks.length) return "No tasks yet. Add one with /task add.";
    return tasks.map((t) => `\`#${t.id}\` **${t.title}** · ${P.scheduleLabel(t)}`).join("\n");
  }

  if (opt.sub === "add") {
    const title = String(opt.title || "").trim();
    const when = parseWhen(opt.when);
    if (when.error) return when.error;
    const task = { id: P.nextTaskId(tasks, [doc.last_id || 0]), title, ...when.task };
    const next = tasks.concat(task);
    const errors = P.validateTasks(next);
    if (errors.length) return errors.join("\n");
    await saveTasks(mq, dev, doc, next);
    return `Added **${title}** (${P.scheduleLabel(task)}). Gad gets it at the next sync (within 10 minutes).`;
  }

  if (opt.sub === "remove") {
    const id = Number(opt.id);
    const t = tasks.find((x) => x.id === id);
    if (!t) return `No task #${id}. See the numbers with /task list.`;
    await saveTasks(mq, dev, doc, tasks.filter((x) => x.id !== id));
    return `Removed **${t.title}**.`;
  }
  return "Unknown command.";
}

async function cmdStatus(env, mq, user) {
  const backupError = await env.KV.get("backup:last-error");
  const { dev } = await myDevice(mq, user);
  if (!dev) return "Your profile has no device yet.";
  const t = topic(dev.id, "progress");
  const p = parse((await mq.read([t])).get(t));
  if (!p) return "Gad hasn't synced yet. It will after it connects to Wi-Fi.";
  const lv = P.levelInfo(p.exp_x10 || 0);
  const done = (p.done || []).length, total = (p.today || []).length;
  return [
    `**Lv ${lv.level}** (${lv.inLevel}/${lv.cost} exp)`,
    `Happiness ${Math.round((p.happiness_x10 || 0) / 10)}%`,
    `Tasks today ${done}/${total}`,
    `Streak ${p.streak || 0} (x${((p.mult_x10 || 10) / 10).toFixed(1)})`,
    p.words_today ? `Words ${p.words_today}` : null,
    p.focus_min_today ? `Focus ${p.focus_min_today} min` : null,
    `Last sync ${P.timeAgo(p.at || 0)}`,
    backupError ? `⚠ Nightly backup failed (${backupError}): tell the admin` : null,
  ].filter(Boolean).join(" · ");
}

async function cmdWords(env, mq, user, opt) {
  const { dev } = await myDevice(mq, user);
  if (!dev) return "Your profile has no device yet.";
  const n = Math.floor(Number(opt.count));
  if (!(n >= 1 && n <= 99999)) return "Words must be between 1 and 99999.";
  // List of the last 20 additions: the device counts those with a new number (seq)
  const t = topic(dev.id, "words");
  const doc = await readList(env, mq, t, { v: 1, items: [] });
  const items = doc.items || [];
  const seq = items.reduce((m, x) => Math.max(m, x.seq || 0), 0) + 1;
  const next = items.concat({ seq, n, at: Math.floor(Date.now() / 1000) }).slice(-20);
  await mq.publish(t, JSON.stringify({ v: 1, items: next }));
  return `Added **${n}** words. Gad gets them at the next sync (within 10 minutes).`;
}

async function cmdGesture(env, mq, user, opt) {
  const { dev, partner } = await myDevice(mq, user);
  if (!dev) return "Your profile has no device yet.";
  if (!partner) return "Your device has no partner to send gestures to.";
  const g = Number(opt.type);
  if (!(g >= 0 && g < P.GESTURES.length)) return "Unknown gesture.";
  // Same list the device publishes: the bot appends a gesture at the end
  const t = topic(dev.id, "gestures");
  const doc = await readList(env, mq, t, { v: 1, items: [] });
  const items = doc.items || [];
  const seq = items.reduce((m, x) => Math.max(m, x.seq || 0), 0) + 1;
  const next = items.concat({ seq, g, at: Math.floor(Date.now() / 1000) }).slice(-10);
  await mq.publish(t, JSON.stringify({ v: 1, items: next }));
  return `Sent **${P.GESTURES[g]}**.`;
}

// Runs an already accepted command and replies to Discord (in the background)
async function run(env, interaction, discordId, user) {
  const name = interaction.data.name;
  const opt = options(interaction.data);
  let reply;
  let mq;
  try {
    mq = await broker(env);
    if (name === "link") reply = await cmdLink(env, mq, discordId, opt);
    else if (name === "unlink") reply = await cmdUnlink(env, discordId);
    else if (name === "task") reply = await cmdTask(env, mq, user, opt);
    else if (name === "status") reply = await cmdStatus(env, mq, user);
    else if (name === "gesture") reply = await cmdGesture(env, mq, user, opt);
    else if (name === "words") reply = await cmdWords(env, mq, user, opt);
    else reply = "Unknown command.";
  } catch (e) {
    reply = "Gad's server didn't answer. Try again in a minute.";
    console.log("error:", e && e.message);          // never passwords or tokens in the logs
  } finally {
    if (mq) mq.close();
  }
  await followUp(env, interaction.token, reply);
}

// Daily command cap. It is "roughly" precise: two commands at the same instant
// can count as one (KV is not an exact counter). That is fine: it is there against excess.
// Besides the global cap there is a cap per Discord account: this way a single person
// (even unlinked, spamming /link) cannot block the bot for the others.
async function underDailyLimit(env, discordId) {
  const day = new Date().toISOString().slice(0, 10);
  const mineKey = `count:${day}:${discordId}`;
  const mine = Number(await env.KV.get(mineKey)) || 0;
  if (mine >= USER_DAILY_LIMIT) return false;
  const key = `count:${day}`;
  const n = Number(await env.KV.get(key)) || 0;
  if (n >= DAILY_LIMIT) return false;
  await env.KV.put(mineKey, String(mine + 1), { expirationTtl: 2 * 86400 });
  await env.KV.put(key, String(n + 1), { expirationTtl: 2 * 86400 });
  return true;
}

// ---------------------------------------------------------------------------
// Nightly backup (Cron Trigger): at 3:55 Italian time, right before the pets' day
// changes at 4:00, it saves config, tasks, progress and December 17 messages of all
// devices in ONE KV entry: backup:<day that is ending>. One write per night.
// Cloudflare works in UTC and does not know daylight saving: the cron runs at 1:55 and 2:55 UTC
// and we save only when it is 3 in Rome (the other run does nothing).
// To read one back:  npx wrangler kv key get "backup:2026-11-21" --binding KV --remote
// ---------------------------------------------------------------------------
async function nightlyBackup(env) {
  const now = new Date();
  const romeHour = Number(new Intl.DateTimeFormat("en-GB", { timeZone: "Europe/Rome", hour: "2-digit", hourCycle: "h23" }).format(now));
  if (romeHour !== 3) return;
  let mq;
  try {
    mq = await broker(env);
    const got = await mq.read([`${ROOT}/config`, `${ROOT}/dev/+/tasks`, `${ROOT}/dev/+/progress`,
      `${ROOT}/dev/+/anniversary`, `${ROOT}/dev/+/words`], 3000);
    const topics = Object.fromEntries(got);
    const day = romeLogicalToday(now);                     // at 3:55 it is still "yesterday"
    // Kept 90 days: enough to fix a mistake, without keeping personal data forever
    await env.KV.put(`backup:${day}`, JSON.stringify({ v: 1, at: Math.floor(now.getTime() / 1000), topics }),
      { expirationTtl: 90 * 86400 });
    await env.KV.delete("backup:last-error");
  } catch (e) {
    // Without this, a backup failing every night would go unnoticed
    await env.KV.put("backup:last-error", `${now.toISOString().slice(0, 10)} ${(e && e.message) || "error"}`,
      { expirationTtl: 30 * 86400 });
    throw e;
  } finally {
    if (mq) mq.close();
  }
}

export default {
  async scheduled(event, env, ctx) {
    ctx.waitUntil(nightlyBackup(env));
  },

  async fetch(request, env, ctx) {
    if (request.method !== "POST") return new Response("Gad bot", { status: 200 });
    const body = await request.text();
    if (!(await verify(request, body, env.DISCORD_PUBLIC_KEY))) return new Response("bad signature", { status: 401 });

    const interaction = JSON.parse(body);
    if (interaction.type === 1) return json({ type: 1 });              // Discord PING
    if (interaction.type !== 2) return json({ type: 4, data: { content: "Unsupported.", flags: EPHEMERAL } });

    // Account not linked: reply right away, without counting the command (no KV write)
    const discordId = (interaction.member && interaction.member.user.id) || interaction.user.id;
    const name = interaction.data.name;
    let user = null;
    if (name !== "link" && name !== "unlink") {
      user = await env.KV.get(`user:${discordId}`);
      if (!user) {
        return json({ type: 4, data: { flags: EPHEMERAL,
          content: "First link your account: on the web page open Profile > Link Discord, then use /link." } });
      }
    }
    if (!(await underDailyLimit(env, discordId))) {
      return json({ type: 4, data: { content: "Daily limit reached, try tomorrow.", flags: EPHEMERAL } });
    }
    ctx.waitUntil(run(env, interaction, discordId, user));
    return json({ type: 5, data: { flags: EPHEMERAL } });              // "Gad is thinking..."
  },
};

