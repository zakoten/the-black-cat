// app.js
// The "The Black Cat" web page (the tavern where Gad and the other characters live):
// login, profile (tasks and progress), read-only partner, December 17 message, admin area. Everything goes through the MQTT broker
// (see docs/protocollo-mqtt.md): the page has no server of its own.

(function () {
  "use strict";

  const P = window.GadProtocol;
  const CFG = window.GAD_CONFIG;
  const params = new URLSearchParams(location.search);
  // ?broker=ws://127.0.0.1:9001 for testing, only when the page runs on the PC:
  // online, a link with ?broker= could send the passwords to a foreign broker
  const IS_LOCAL = ["localhost", "127.0.0.1"].includes(location.hostname);
  const BROKER = (IS_LOCAL && params.get("broker")) || CFG.brokerUrl;
  const ROOT = CFG.topicRoot;
  const DEVICE_IDS = ["d1", "d2", "d3"];
  const LOGIN_KEY = "gad.login";
  // Device characters (progress.character, see docs/protocollo-mqtt.md): name and image
  const CHARACTERS = ["Gad", "Noah", "Violet", "Lyre", "Sylvia"];
  const MONTHS_LONG = ["January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December"];

  // ------------------------------------------------------------------------
  // Page state
  // config: undefined = not arrived yet, null = does not exist
  // ------------------------------------------------------------------------
  const S = {
    client: null, user: null, status: "off", connecting: false, loginError: "",
    loaded: false, config: undefined,
    tasks: {}, progress: {}, anniversary: {}, command: {},
    sheet: null,          // task in modifica
    annDraft: {},         // December 17 message being written, per recipient device
    adminDraft: null,     // configurazione in modifica nell'area admin
  };

  const topic = (dev, kind) => `${ROOT}/dev/${dev}/${kind}`;
  const isAdmin = () => S.user === CFG.adminUser;

  // ------------------------------------------------------------------------
  // Small helper to create elements without ever using innerHTML
  // (text written by users always ends up in textContent)
  // ------------------------------------------------------------------------
  function h(tag, props, ...kids) {
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
      if (v == null || v === false) continue;
      if (k === "class") el.className = v;
      else if (k === "text") el.textContent = v;
      else if (k.startsWith("on")) el.addEventListener(k.slice(2), v);
      else if (k in el) el[k] = v;
      else el.setAttribute(k, v === true ? "" : v);
    }
    for (const kid of kids.flat(Infinity)) {
      if (kid == null || kid === false) continue;
      el.append(kid instanceof Node ? kid : document.createTextNode(String(kid)));
    }
    return el;
  }

  // Login: with "Remember me" it stays in the browser (localStorage), otherwise only while the tab is
  // open (sessionStorage). On someone else's computer do not choose "Remember me".
  function storageGet(key) {
    for (const st of [sessionStorage, localStorage]) {
      try { const v = JSON.parse(st.getItem(key)); if (v) return v; } catch { /* private mode */ }
    }
    return null;
  }
  function storageSet(key, v, remember) {
    try { (remember ? localStorage : sessionStorage).setItem(key, JSON.stringify(v)); } catch { /* private mode */ }
  }
  function storageDel(key) {
    for (const st of [sessionStorage, localStorage]) { try { st.removeItem(key); } catch { /* nothing */ } }
  }

  let toastTimer;
  function toast(text) {
    const t = document.getElementById("toast");
    t.textContent = text;
    t.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => t.classList.remove("show"), 2600);
  }

  // ------------------------------------------------------------------------
  // MQTT
  // ------------------------------------------------------------------------
  function connect(user, pass, remember) {
    disconnect();
    Object.assign(S, {
      user, status: "connecting", connecting: true, loginError: "", loaded: false, config: undefined,
      tasks: {}, progress: {}, anniversary: {}, command: {}, adminDraft: null, annDraft: {}, subs: [],
      got: new Set(), subAt: {}, denied: new Set(),
    });
    render();

    const client = mqtt.connect(BROKER, {
      username: user,
      password: pass,
      clientId: `web-${user}-${Math.random().toString(16).slice(2, 8)}`,
      clean: true,
      protocolVersion: 4,
      reconnectPeriod: 4000,
      connectTimeout: 10000,
    });
    S.client = client;
    let everConnected = false;

    const fail = (msg) => {
      if (S.client !== client || everConnected) return;
      client.end(true);
      Object.assign(S, { client: null, user: null, status: "off", connecting: false, loginError: msg });
      storageDel(LOGIN_KEY);
      render();
    };
    const giveUp = setTimeout(() => fail("Can't reach the server. Check your connection and try again."), 12000);

    client.on("connect", () => {
      clearTimeout(giveUp);
      everConnected = true;
      S.status = "on";
      S.connecting = false;
      storageSet(LOGIN_KEY, { user, pass, remember: !!remember }, remember);
      // Also after a reconnection: we subscribe again and wait for the data to arrive
      // again, instead of editing the list seen before losing the connection
      S.subs = [];
      S.got = new Set();
      S.subAt = {};
      S.denied = new Set();
      // Configuration first: from it we know which device is ours and which is the partner's,
      // and we subscribe only to their topics (see updateSubs)
      client.subscribe(`${ROOT}/config`, { qos: 1 }, (err) => {
        if (err) { toast("Couldn't load data. Pull to refresh."); return; }
        // Retained messages arrive right after subscribing: we wait a moment
        // before saying "loaded", so we never write over data not read yet.
        setTimeout(() => {
          if (S.config === undefined) S.config = null;
          updateSubs();
        }, 800);
      });
      render();
    });

    client.on("message", onMessage);
    client.on("reconnect", () => { if (everConnected) { S.status = "connecting"; renderStatus(); } });
    client.on("offline", () => { if (S.client === client && everConnected) { S.status = "off"; renderStatus(); } });
    client.on("error", (err) => {
      const auth = err && [4, 5, 134, 135].includes(err.code);
      if (auth) fail("Wrong username or password.");
    });
  }

  // Device topics this profile needs: the admin sees them all; the others only their
  // own tasks and progress, the partner's, and the December 17 message they write for the partner.
  // Your own December 17 message is not read: it is a surprise.
  // A device's task list is shown and edited only when it has really arrived from the
  // broker: starting from an empty list because the network is slow would erase it. Every device
  // always has a tasks document (the admin creates it when saving the configuration), so if after
  // LIST_WAIT_MS it has not arrived it is not "empty": it was not delivered.
  const LIST_WAIT_MS = 5000;
  function tasksState(devId) {
    const t = topic(devId, "tasks");
    if (S.got.has(t)) return "ok";
    if (S.denied.has(t) || S.denied.has(`${ROOT}/dev/+/tasks`)) return "denied";
    const at = S.subAt[t] || S.subAt[`${ROOT}/dev/+/tasks`];     // the admin subscribes with +
    if (at && Date.now() - at >= LIST_WAIT_MS) return "missing";
    return "loading";
  }

  function wantedSubs() {
    if (isAdmin()) return ["tasks", "progress", "anniversary", "command"].map((k) => `${ROOT}/dev/+/${k}`);
    const me = myDevice();
    if (!me) return [];
    const partner = partnerOf(me.id);
    const out = [topic(me.id, "tasks"), topic(me.id, "progress")];
    if (partner) out.push(topic(partner, "tasks"), topic(partner, "progress"), topic(partner, "anniversary"));
    return out;
  }

  function updateSubs() {
    const client = S.client;
    if (!client || S.config === undefined) return;
    const want = wantedSubs();
    const old = S.subs;
    let add = want.filter((t) => !old.includes(t));
    S.subs = want;
    if (old.some((t) => !want.includes(t))) {
      // something is no longer needed (e.g. pair changed): start clean and read everything again
      client.unsubscribe(old);
      for (const kind of ["tasks", "progress", "anniversary", "command"]) S[kind] = {};
      S.got = new Set();
      S.subAt = {};
      S.loaded = false;
      add = want;
    }
    const done = () => setTimeout(() => { if (S.client === client) { S.loaded = true; render(); } }, 800);
    if (!add.length) { if (!S.loaded) done(); return; }
    client.subscribe(add, { qos: 1 }, (err, granted) => {
      if (err) { toast("Couldn't load your data. Reload the page."); return; }   // network: retried on reconnection
      const now = Date.now();
      for (const g of granted || []) {
        if (g.qos === 128) S.denied.add(g.topic);     // the broker does not give permission (ACL)
        else S.subAt[g.topic] = now;
      }
      setTimeout(render, LIST_WAIT_MS + 100);       // to show "not arrived" if it does not arrive
      if (!S.loaded) done();
    });
  }

  function disconnect() {
    if (S.client) { S.client.end(true); S.client = null; }
  }

  function onMessage(t, payload) {
    const text = payload.toString();
    let data = null;
    if (text) { try { data = JSON.parse(text); } catch { return; } }
    S.got.add(t);

    if (t === `${ROOT}/config`) {
      const first = S.config === undefined;
      S.config = data;
      // Admin draft made with sample values while the real configuration had not
      // arrived yet: we throw it away, otherwise saving it would overwrite the real one
      if (S.adminDraft && S.adminDraft.fromDefaults && data) {
        S.adminDraft = null;
        toast("Configuration loaded from the server");
      }
      if (!first) updateSubs();                     // pairs or profiles changed
    } else {
      const m = t.match(/\/dev\/(d\d)\/(tasks|progress|anniversary|command)$/);
      if (!m) return;
      const [, dev, kind] = m;
      const removed = !data || (kind === "anniversary" && !data.text);   // empty text = letter removed
      if (removed) delete S[kind][dev]; else S[kind][dev] = data;
    }
    if (S.loaded) render();
  }

  // Writes a retained message (null = delete)
  function publish(t, obj) {
    if (!S.client || S.status !== "on") { toast("You're offline. Try again in a moment."); return false; }
    S.client.publish(t, obj == null ? "" : JSON.stringify(obj), { qos: 1, retain: true }, (err) => {
      if (err) toast("Couldn't save. Try again.");
    });
    return true;
  }

  // ------------------------------------------------------------------------
  // Derived data
  // ------------------------------------------------------------------------
  const devices = () => (S.config && S.config.devices) || [];
  const deviceById = (id) => devices().find((d) => d.id === id);
  const deviceName = (id) => { const d = deviceById(id); return (d && (d.name || d.user)) || id; };
  const myDevice = () => devices().find((d) => d.user === S.user);

  function partnerOf(id) {
    for (const [a, b] of (S.config && S.config.pairs) || []) {
      if (a === id) return b;
      if (b === id) return a;
    }
    return null;
  }

  function nextAnniversaryYear(now = new Date()) {
    const y = now.getFullYear();
    return (now.getMonth() === 11 && now.getDate() > 17) ? y + 1 : y;
  }

  // ------------------------------------------------------------------------
  // Rendering
  // If the user is typing in a field, we postpone the redraw:
  // otherwise they would lose the cursor with every incoming message.
  // ------------------------------------------------------------------------
  let pendingRender = false;
  function render() {
    const app = document.getElementById("app");
    const a = document.activeElement;
    if (a && app.contains(a) && /^(INPUT|TEXTAREA|SELECT)$/.test(a.tagName)) {
      if (!pendingRender) {
        pendingRender = true;
        a.addEventListener("blur", () => { pendingRender = false; render(); }, { once: true });
      }
      return;
    }
    document.body.className = S.user ? "in-room" : "at-door";
    app.replaceChildren(S.user ? viewApp() : viewLogin());
    if (window.GadPixels) window.GadPixels.draw(app);
  }

  function renderStatus() {
    const el = document.querySelector(".status");
    if (!el) return;
    el.className = "status " + (S.status === "on" ? "on" : S.status === "off" ? "off" : "");
    el.textContent = S.status === "on" ? "Online" : S.status === "off" ? "Offline" : "Connecting";
  }

  // Empty <svg>: pixels.js (GadPixels.draw) fills it after the redraw
  function svg(cls) {
    const el = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    el.setAttribute("class", "px " + cls);
    return el;
  }

  function signBoard(chain) {
    return h("div", { class: "sign" }, chain && h("div", { class: "chain" }, h("i"), h("i")),
      h("div", { class: "board" }, svg("cat"), h("h1", { text: "The Black Cat" })));
  }

  // Ceiling beam and floor: visible only on desktop
  function roomDeco() {
    return h("div", { class: "deco", "aria-hidden": "true" }, h("div", { class: "ceiling" }), h("div", { class: "floor" }));
  }

  function header(title) {
    const status = h("span", { class: "status" });
    const top = h("div", { class: "top" }, roomDeco(), signBoard(false),
      h("div", { class: "greet" }, h("span", { text: title }), status, h("div", { class: "spacer" }),
        h("button", { class: "ghost btn-leave", text: "Leave", onclick: leave })));
    queueMicrotask(renderStatus);
    return top;
  }

  function leave() {
    disconnect(); storageDel(LOGIN_KEY);
    Object.assign(S, { user: null, status: "off", loaded: false, config: undefined });
    render();
  }

  // The exit is in the header: no need for a button at the bottom here
  function signOutButton() { return null; }

  // ---- Login ---------------------------------------------------------------
  function viewLogin() {
    const user = h("input", { id: "user", autocomplete: "username", autocapitalize: "none", spellcheck: false, required: true });
    const pass = h("input", { id: "pass", type: "password", autocomplete: "current-password", required: true });
    const remember = h("input", { id: "remember", type: "checkbox" });
    const notSet = BROKER.includes("REPLACE-ME");
    const door = h("div", { class: "doorway", "aria-hidden": "true" },
      h("div", { class: "lintel" }), h("div", { class: "jamb" }),
      h("div", { class: "door" }, svg("win"), h("i", { class: "hinge a" }), h("i", { class: "hinge b" }), h("i", { class: "knob" })),
      h("div", { class: "step" }));
    const lamp = h("div", { class: "lamp-post", "aria-hidden": "true" }, svg("beamend"), h("i", { class: "lchain" }), svg("lantern"));
    return h("div", {},
      h("div", { class: "entrance" },
        h("div", { class: "porch" }, h("div", { class: "hang" }, signBoard(true)), door, lamp),
        h("form", { class: "notice login", onsubmit: (e) => {
          e.preventDefault();
          if (user.value.trim() && pass.value) connect(user.value.trim(), pass.value, remember.checked);
        } },
          h("h2", { text: "Knock knock." }),
          h("p", { class: "dim", text: "Who's there?" }),
          h("label", { for: "user", text: "Username" }), user,
          h("label", { for: "pass", text: "Password" }), pass,
          h("label", { class: "remember", for: "remember" }, remember, h("span", { text: "Remember me on this device" })),
          S.loginError && h("div", { class: "errors", text: S.loginError }),
          notSet && h("div", { class: "errors", text: "Server address not set yet (web/config.js)." }),
          h("div", { class: "buttons" },
            h("button", { type: "submit", disabled: S.connecting, text: S.connecting ? "Opening the door..." : "Come in" })),
          h("div", { class: "tiny", text: "Only regulars have a key." }))),
      h("div", { class: "ground", "aria-hidden": "true" }, h("div", { class: "base" }), h("div", { class: "street" })));
  }

  // ---- After login --------------------------------------------------------
  function viewApp() {
    if (!S.loaded) {
      return h("div", {}, header("Welcome"), h("div", { class: "card dim", style: "margin-top:20px", text: "Lighting the lanterns..." }));
    }
    if (isAdmin()) return viewAdmin();

    const dev = myDevice();
    if (!S.config || !dev) {
      return h("div", {}, header("Welcome"),
        h("div", { class: "card", style: "margin-top:20px" },
          h("p", { style: "margin:0", text: !S.config
            ? "Nothing set up yet. Ask the admin to create the configuration."
            : "This profile isn't linked to a device yet. Ask the admin." })),
        signOutButton());
    }
    return viewProfile(dev);
  }

  function viewProfile(dev) {
    const partner = partnerOf(dev.id);
    const doc = S.tasks[dev.id] || { tasks: [] };
    const full = doc.tasks.length >= P.MAX_TASK_DEFS;
    const ready = tasksState(dev.id);
    const tasksBlock = ready === "ok"
      ? h("div", { class: "chalk" },
          h("div", { class: "chalk-title", text: `All tasks · ${doc.tasks.length}/${P.MAX_TASK_DEFS}` }),
          doc.tasks.map((t) => h("div", { class: "item button", onclick: () => openSheet(dev.id, t) },
            h("div", { class: "spacer" },
              h("div", { class: "title", text: t.title }),
              h("div", { class: "sub", text: P.scheduleLabel(t) })),
            h("span", { class: "chev", text: "›" }))),
          h("div", { class: "item button add", onclick: () => full ? toast(`Max ${P.MAX_TASK_DEFS} tasks.`) : openSheet(dev.id, null) },
            h("div", { class: "title", text: "+ Add a task" })))
      : h("div", { class: "chalk" }, h("div", { class: "empty", text: ready === "loading" ? "Loading tasks..."
          : ready === "denied" ? "No permission to read your tasks on the server. Ask the admin."
          : "Your task list didn't load. Reload the page in a moment. If it keeps happening, ask the admin to save the configuration once." }));

    return h("div", {},
      header(`Evening, ${dev.name || dev.user}`),
      h("div", { class: "cols" },
        h("div", { class: "col" },
          h("div", { class: "o1" }, h("div", { class: "label", text: "Your regular" }), progressCard(dev.id, true)),
          h("div", { class: "o6" }, h("div", { class: "label r", text: "Discord" }), discordCard())),
        h("div", { class: "col" },
          h("div", { class: "o2 hung" }, todayList(dev.id, "Tonight's board")),
          h("div", { class: "o3" },
            h("div", { class: "hung", style: "margin-top:26px" }, tasksBlock),
            h("p", { class: "note", text: `Up to ${P.MAX_TASKS_PER_DAY} tasks a day. Your regular picks up changes the next time it's online.` }))),
        partner && h("div", { class: "col" },
          h("div", { class: "o4" },
            h("div", { class: "label r", text: `${deviceName(partner)}'s regular` }), progressCard(partner, false),
            h("div", { style: "height:12px" }), todayList(partner)),
          h("div", { class: "o5" }, h("div", { class: "label", text: "A letter for December 17" }), anniversaryCard(dev, partner)))));
  }

  // Link to the Discord bot (bot/src/index.js): the page creates a 6-digit code and
  // publishes it on gad/v1/link/<profile>; on Discord you type /link code:<code> within 10 minutes.
  function discordCard() {
    const lc = S.linkCode;
    const fresh = lc && Date.now() - lc.at * 1000 < 10 * 60 * 1000;
    return h("div", { class: "card" },
      h("p", { class: "dim small", style: "margin:0 0 10px",
        text: "Plan tasks, check your regular and send hugs from Discord." }),
      fresh
        ? h("p", { style: "margin:0", text: `In Discord type  /link code:${lc.code}  within 10 minutes.` })
        : h("button", { class: "ghost", text: "Link Discord", onclick: () => {
            const n = crypto.getRandomValues(new Uint32Array(1))[0] % 1000000;
            const doc = { v: 1, code: String(n).padStart(6, "0"), at: Math.floor(Date.now() / 1000) };
            const t = `${ROOT}/link/${S.user}`;
            if (publish(t, doc)) {
              S.linkCode = doc;
              render();
              // expired: we do not leave it on the broker (the bot already deletes it when used)
              setTimeout(() => { if (S.linkCode === doc) { publish(t, null); S.linkCode = null; render(); } }, 10 * 60 * 1000);
            }
          } }));
  }

  function progressCard(devId, mine) {
    const p = S.progress[devId];
    const ch = p && Number.isInteger(p.character) && CHARACTERS[p.character] ? p.character : 0;
    const portrait = (empty) => h("div", { class: "portrait" + (empty ? " empty" : "") },
      !empty && h("img", { class: "sprite", src: `sprites/${CHARACTERS[ch].toLowerCase()}.png`, alt: CHARACTERS[ch] }));
    if (!p) {
      return h("div", { class: "frame" }, h("div", { class: "who" }, portrait(true),
        h("div", {}, h("div", { class: "name", text: "Not here yet" }),
          h("div", { class: "sub", text: "Shows up once the device connects to Wi-Fi." }))));
    }
    const info = P.levelInfo(p.exp_x10 || 0);
    const happy = Math.round((p.happiness_x10 || 0) / 10);
    const mult = ((p.mult_x10 || 10) / 10).toFixed(1);
    const isToday = p.day === P.logicalToday();
    const pct = info.cost ? Math.round((info.inLevel / info.cost) * 100) : 100;
    const stat = (value, label) => h("div", { class: "stat" }, h("div", { class: "value", text: value }), h("div", { class: "label", text: label }));

    return h("div", { class: "frame" },
      h("div", { class: "who" }, portrait(false),
        h("div", { class: "spacer" },
          h("div", { class: "name", text: CHARACTERS[ch] }),
          h("div", { class: "sub", text: `Level ${info.level} · ${P.timeAgo(p.at)}` }),
          h("div", { class: "bar", title: info.cost ? `${info.inLevel} / ${info.cost} exp` : "Max level" }, h("i", { style: `width:${pct}%` })),
          h("div", { class: "sub", style: "margin-top:8px", text: `Happiness ${happy}%` }),
          h("div", { class: "bar happy" }, h("i", { style: `width:${happy}%` })))),
      h("div", { class: "stat-grid" },
        stat(`${p.streak || 0}`, p.streak === 1 ? "day streak" : "days streak"),
        stat(`x${mult}`, "exp bonus"),
        stat(isToday ? `${(p.done || []).length}/${(p.today || []).length}` : "-", "tasks today")),
      mine && isToday && (p.words_today || p.focus_min_today) ? h("div", { class: "stat-grid" },
        stat(`${p.words_today || 0}`, "words"),
        stat(`${p.focus_min_today || 0}m`, "focus"),
        stat(info.cost ? `${info.inLevel}/${info.cost}` : "max", "exp")) : null);
  }

  function todayList(devId, title) {
    const today = P.logicalToday();
    const tasks = ((S.tasks[devId] || {}).tasks || []).filter((t) => P.appliesOn(t, today)).slice(0, P.MAX_TASKS_PER_DAY);
    const p = S.progress[devId];
    const done = new Set(p && p.day === today ? p.done || [] : []);
    return h("div", { class: "chalk" },
      title && h("div", { class: "chalk-title", text: title }),
      tasks.length ? tasks.map((t) =>
        h("div", { class: "item" + (done.has(t.id) ? " done" : "") },
          h("span", { class: "check" + (done.has(t.id) ? " done" : "") }),
          h("div", { class: "title", text: t.title })))
        : h("div", { class: "empty", text: "No tasks today" }));
  }

  // ---- December 17 message (FR-40) ------------------------------------
  // Written in the PARTNER's topic. The received message is never shown: it is a surprise.
  function anniversaryCard(dev, partner) {
    const saved = S.anniversary[partner];
    const draft = S.annDraft[partner] ?? (saved ? saved.text : "");
    const counter = h("div", { class: "counter" });
    const area = h("textarea", { maxLength: P.MAX_ANNIVERSARY, placeholder: `Write something for ${deviceName(partner)}...`, value: draft });
    const update = () => { counter.textContent = `${area.value.length} / ${P.MAX_ANNIVERSARY}`; S.annDraft[partner] = area.value; };
    area.addEventListener("input", update);
    update();

    const save = () => {
      const text = P.toPlain(area.value).trim();
      const error = P.letterError(text);
      if (error) { toast(error); return; }
      const year = nextAnniversaryYear();
      // Letter removed: an empty text is sent. By deleting the message from the broker, a device
      // that is off at that moment would not know and on the 17th would show the old letter
      const msg = { v: 1, year, from: dev.id, text };
      if (publish(topic(partner, "anniversary"), msg)) {
        if (text) S.anniversary[partner] = msg; else delete S.anniversary[partner];
        delete S.annDraft[partner];
        toast(text ? "Letter sealed" : "Letter removed");
        area.blur();
      }
    };
    return h("div", {},
      h("div", { class: "letter" },
        h("p", { class: "small", style: "color:#7a5f43",
          text: `${deviceName(partner)}'s regular reads it on December 17. This page doesn't show it to them.` }),
        area, counter,
        saved && h("p", { class: "small", style: "margin:8px 0 0;color:#7a5f43", text: `Sealed for ${saved.year}.` }),
        h("div", { class: "seal", text: "\u2665" })),
      h("div", { class: "buttons", style: "margin-top:26px" }, h("button", { text: "Seal the letter", onclick: save })));
  }

  // ---- Sheet to create / edit a task --------------------------------
  function openSheet(devId, task) {
    S.sheet = {
      devId,
      isNew: !task,
      task: task ? JSON.parse(JSON.stringify(task)) : { title: "", type: "daily", days: [1, 2, 3, 4, 5], date: P.logicalToday() },
      errors: [],
    };
    if (S.sheet.task.type !== "weekdays" && !S.sheet.task.days) S.sheet.task.days = [1, 2, 3, 4, 5];
    if (S.sheet.task.type !== "once" && !S.sheet.task.date) S.sheet.task.date = P.logicalToday();
    if (!S.sheet.task.dates) S.sheet.task.dates = [];
    renderSheet();
  }

  function closeSheet() { S.sheet = null; renderSheet(); }

  function renderSheet() {
    let host = document.getElementById("sheet");
    if (!S.sheet) { if (host) host.remove(); return; }
    if (!host) { host = h("div", { id: "sheet" }); document.body.append(host); }
    const sh = S.sheet, t = sh.task;

    const counter = h("div", { class: "counter", text: `${t.title.length} / ${P.MAX_TITLE}` });
    const title = h("input", { value: t.title, maxLength: P.MAX_TITLE, placeholder: "e.g. Drink water",
      autocapitalize: "sentences", oninput: (e) => { t.title = e.target.value; counter.textContent = `${t.title.length} / ${P.MAX_TITLE}`; } });

    const typeBtn = (type, label) => h("button", { type: "button", class: t.type === type ? "on" : "",
      text: label, onclick: () => { t.type = type; renderSheet(); } });

    const order = [1, 2, 3, 4, 5, 6, 0];   // Monday first
    const days = h("div", { class: "days" }, order.map((d) => h("button", { type: "button",
      class: t.days.includes(d) ? "on" : "", text: P.DAY_NAMES[d].slice(0, 2),
      onclick: () => { t.days = t.days.includes(d) ? t.days.filter((x) => x !== d) : t.days.concat(d); renderSheet(); } })));

    const date = h("input", { type: "date", value: t.date, min: P.logicalToday(), onchange: (e) => { t.date = e.target.value; } });

    // Task on several dates: pick a date and add it to the list (at most P.MAX_DATES)
    const addDate = h("input", { type: "date", min: P.logicalToday(), onchange: (e) => {
      const v = e.target.value;
      if (P.isValidDate(v) && !t.dates.includes(v) && t.dates.length < P.MAX_DATES) t.dates = t.dates.concat(v).sort();
      renderSheet();
    } });
    const dateChips = h("div", { class: "chips" }, t.dates.map((d) => h("button", { type: "button", class: "chip",
      text: `${P.formatDate(d)}  \u00d7`, "aria-label": `Remove ${P.formatDate(d)}`,
      onclick: () => { t.dates = t.dates.filter((x) => x !== d); renderSheet(); } })));

    host.replaceChildren(h("div", { class: "sheet-bg", onclick: (e) => { if (e.target === e.currentTarget) closeSheet(); } },
      h("div", { class: "sheet", role: "dialog", "aria-modal": "true" },
        h("h3", { text: sh.isNew ? "New task" : "Edit task" }),
        h("label", { text: "Name" }), title, counter,
        h("label", { text: "When" }),
        h("div", { class: "segmented" }, typeBtn("daily", "Every day"), typeBtn("weekdays", "Some days"), typeBtn("once", "One day"), typeBtn("dates", "Dates")),
        t.type === "weekdays" && [h("label", { text: "Days" }), days],
        t.type === "once" && [h("label", { text: "Date" }), date],
        t.type === "dates" && [h("label", { text: `Dates (${t.dates.length}/${P.MAX_DATES})` }), dateChips,
          t.dates.length < P.MAX_DATES && addDate],
        sh.errors.length > 0 && h("div", { class: "errors" }, sh.errors.map((e) => h("div", { text: e }))),
        h("div", { class: "buttons" },
          h("button", { text: "Save", onclick: saveSheet }),
          !sh.isNew && h("button", { class: "danger", text: "Delete task", onclick: deleteFromSheet }),
          h("button", { class: "ghost", text: "Cancel", onclick: closeSheet })))));
    if (sh.isNew && !t.title) setTimeout(() => title.focus(), 50);
  }

  // Keeps only the fields needed by the chosen type
  function cleanTask(t, id) {
    const out = { id, title: P.toPlain(t.title).trim(), type: t.type };
    if (t.type === "weekdays") out.days = [...new Set(t.days)].sort((a, b) => a - b);
    if (t.type === "once") out.date = t.date;
    if (t.type === "dates") out.dates = [...new Set(t.dates)].sort();
    return out;
  }

  function writeTasks(devId, list) {
    if (tasksState(devId) !== "ok") { toast("Tasks aren't loaded yet. Try again in a moment."); return false; }
    const old = S.tasks[devId] || { rev: 0, tasks: [] };
    const lastId = Math.max(old.last_id || 0, ...list.map((t) => t.id), 0);
    const doc = { v: 1, rev: (old.rev || 0) + 1, last_id: lastId, tasks: list };
    if (publish(topic(devId, "tasks"), doc)) { S.tasks[devId] = doc; return true; }
    return false;
  }

  function saveSheet() {
    const sh = S.sheet;
    const old = S.tasks[sh.devId] || { tasks: [] };
    const id = sh.isNew ? P.nextTaskId(old.tasks, [old.last_id || 0]) : sh.task.id;
    const task = cleanTask(sh.task, id);
    const list = sh.isNew ? old.tasks.concat(task) : old.tasks.map((t) => (t.id === id ? task : t));
    sh.errors = P.validateTasks(list);
    if (sh.errors.length) { renderSheet(); return; }
    if (writeTasks(sh.devId, list)) { closeSheet(); toast(sh.isNew ? "Task added" : "Task saved"); render(); }
  }

  function deleteFromSheet() {
    const sh = S.sheet;
    if (!confirm(`Delete "${sh.task.title}"?`)) return;
    const old = S.tasks[sh.devId] || { tasks: [] };
    if (writeTasks(sh.devId, old.tasks.filter((t) => t.id !== sh.task.id))) { closeSheet(); toast("Task deleted"); render(); }
  }

  // ---- Area admin (FR-28, FR-30, FR-32, FR-41, FR-45) -------------------------
  function defaultConfig() {
    return {
      v: 1, rev: 0,
      devices: DEVICE_IDS.map((id, i) => ({ id, user: `user${i + 1}`, name: `Device ${i + 1}` })),
      pairs: [["d1", "d2"]],
      together_since: "2020-12-17",
      birthdays: {},
    };
  }

  function viewAdmin() {
    if (!S.adminDraft) {
      S.adminDraft = JSON.parse(JSON.stringify(S.config || defaultConfig()));
      if (!S.config) S.adminDraft.fromDefaults = true;
    }
    const d = S.adminDraft;
    const pair = (d.pairs && d.pairs[0]) || ["", ""];
    const unpaired = DEVICE_IDS.filter((id) => !pair.includes(id));

    // The version number is there from 5 onward
    const seen = (p) => (p ? `Seen ${P.timeAgo(p.at)} · version ${p.fw ? P.fwName(p.fw) : "4 or older"}` : "Never seen");
    const devRows = d.devices.map((dev) => h("div", { class: "item", style: "display:block" },
      h("div", { class: "row" }, h("span", { class: "pill accent", text: dev.id }),
        h("div", { class: "dim small", text: seen(S.progress[dev.id]) })),
      h("label", { text: "Name shown" }),
      h("input", { value: dev.name || "", oninput: (e) => { dev.name = e.target.value; } }),
      h("label", { text: "Username (same as the broker login)" }),
      h("input", { value: dev.user || "", autocapitalize: "none", spellcheck: false, oninput: (e) => { dev.user = e.target.value.trim(); } })));

    const devOptions = (selected) => [h("option", { value: "", text: "None", selected: !selected })]
      .concat(DEVICE_IDS.map((id) => h("option", { value: id, text: `${id}  ${(d.devices.find((x) => x.id === id) || {}).name || ""}`, selected: id === selected })));
    const pairA = h("select", { onchange: (e) => { setPair(e.target.value, pair[1]); } }, devOptions(pair[0]));
    const pairB = h("select", { onchange: (e) => { setPair(pair[0], e.target.value); } }, devOptions(pair[1]));
    function setPair(a, b) { d.pairs = a && b && a !== b ? [[a, b]] : (a || b ? [[a, b]] : []); render(); }

    const together = h("input", { type: "date", value: d.together_since || "", onchange: (e) => { d.together_since = e.target.value; } });

    const birthdayRows = unpaired.map((id) => {
      const [mm, dd] = ((d.birthdays || {})[id] || "-").split("-");
      const month = h("select", { onchange: () => setBirthday(id, month.value, day.value) },
        h("option", { value: "", text: "Month" }),
        MONTHS_LONG.map((m, i) => h("option", { value: String(i + 1).padStart(2, "0"), text: m, selected: mm === String(i + 1).padStart(2, "0") })));
      const day = h("select", { onchange: () => setBirthday(id, month.value, day.value) },
        h("option", { value: "", text: "Day" }),
        Array.from({ length: 31 }, (_, i) => String(i + 1).padStart(2, "0")).map((v) => h("option", { value: v, text: String(Number(v)), selected: dd === v })));
      return [h("label", { text: `Birthday of ${deviceName(id) || id} (${id})` }), h("div", { class: "buttons two", style: "margin-top:0" }, month, day)];
    });
    function setBirthday(id, mm, dd) {
      d.birthdays = d.birthdays || {};
      // even halfway (month only or day only): otherwise redrawing would lose the first choice
      if (mm || dd) d.birthdays[id] = `${mm || ""}-${dd || ""}`; else delete d.birthdays[id];
      render();
    }

    return h("div", { class: "admin" },
      header("Admin"),
      !S.config && h("div", { class: "errors", text: "No configuration on the server yet. Check the values below and save." }),

      h("h2", { text: "Devices" }),
      h("div", { class: "list" }, devRows),

      h("h2", { text: "Pairing" }),
      h("div", { class: "card" },
        h("p", { class: "dim small", style: "margin:0 0 10px", text: "Only these two devices send gestures and meet each other." }),
        h("div", { class: "buttons two", style: "margin-top:0" }, pairA, pairB)),

      h("h2", { text: "Dates" }),
      h("div", { class: "card" },
        h("label", { style: "margin-top:0", text: "Together since (days counter)" }), together,
        birthdayRows),

      h("div", { class: "buttons" }, h("button", { text: "Save configuration", onclick: saveConfig })),

      h("h2", { text: "Status" }),
      DEVICE_IDS.map((id) => [h("div", { class: "dim small", style: "margin:14px 4px 8px", text: `${deviceName(id)} (${id})` }), progressCard(id)]),

      h("h2", { text: "Reset" }),
      h("div", { class: "list" }, DEVICE_IDS.map((id) => h("div", { class: "item" },
        h("div", { class: "spacer" }, h("div", { class: "title", text: deviceName(id) }),
          h("div", { class: "sub", text: S.command[id] ? `Last reset #${S.command[id].reset}` : "Never reset" })),
        h("button", { class: "danger", style: "width:auto", text: "Reset", onclick: () => resetDevice(id) })))),

      h("div", { style: "height:16px" }),
      signOutButton());
  }

  function saveConfig() {
    const d = S.adminDraft;
    if (d.fromDefaults && S.config) { S.adminDraft = null; toast("The server has a configuration: check it and save again."); render(); return; }
    const users = d.devices.map((x) => x.user);
    const errs = [];
    if (users.some((u) => !u)) errs.push("Every device needs a username.");
    if (new Set(users).size !== users.length) errs.push("Usernames must be different.");
    if (users.includes(CFG.adminUser)) errs.push(`"${CFG.adminUser}" is reserved for the admin.`);
    const pair = (d.pairs || [])[0];
    if (pair && (!pair[0] || !pair[1] || pair[0] === pair[1])) errs.push("Pick two different devices to pair, or None for both.");
    if (d.together_since && !P.isValidDate(d.together_since)) errs.push("Check the 'together since' date.");
    if (errs.length) { toast(errs[0]); return; }

    const doc = {
      v: 1,
      rev: ((S.config && S.config.rev) || 0) + 1,
      devices: d.devices.map((x) => ({ id: x.id, user: x.user, name: (x.name || "").trim() })),
      pairs: pair ? [pair] : [],
      together_since: d.together_since || "",
      birthdays: Object.fromEntries(Object.entries(d.birthdays || {}).filter(([id, bd]) => !(pair || []).includes(id) && /^\d\d-\d\d$/.test(bd))),
    };
    if (publish(`${ROOT}/config`, doc)) {
      S.config = doc;
      S.adminDraft = null;
      // Every device must have a tasks document (even empty): this way "not arrived" always means
      // "not delivered" and neither the page nor the bot start from an empty list by mistake
      const missing = DEVICE_IDS.filter((id) => tasksState(id) === "missing");
      if (missing.length && confirm(`${missing.map(deviceName).join(", ")}: no task list on the server.\n\n` +
          "Create an empty one? Do it only if this device really has no tasks.")) {
        // rev = time in seconds: never matches a rev already seen by the device
        for (const id of missing) publish(topic(id, "tasks"), { v: 1, rev: Math.floor(Date.now() / 1000), last_id: 0, tasks: [] });
      }
      toast("Configuration saved");
      render();
    }
  }

  function resetDevice(id) {
    const answer = prompt(`This erases ${deviceName(id)}'s level, exp and streak. It can't be undone.\n\nType RESET to confirm.`);
    if (answer !== "RESET") { if (answer !== null) toast("Not reset"); return; }
    const n = ((S.command[id] && S.command[id].reset) || 0) + 1;
    if (publish(topic(id, "command"), { v: 1, reset: n })) {
      publish(topic(id, "progress"), null);   // no old backup to restore
      S.command[id] = { v: 1, reset: n };
      delete S.progress[id];
      toast(`${deviceName(id)} will ask to reset next time it's online`);
      render();
    }
  }

  // ------------------------------------------------------------------------
  // Start: if the credentials are saved, log in directly
  // ------------------------------------------------------------------------
  const saved = storageGet(LOGIN_KEY);
  if (saved && saved.user && saved.pass) connect(saved.user, saved.pass, saved.remember);
  else render();

  // Every minute updates "Updated 3 min ago" and the day
  setInterval(() => { if (S.loaded) render(); }, 60000);
})();
