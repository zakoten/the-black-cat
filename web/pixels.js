// pixels.js
// Pixel drawings of the page (sign cat, door window, lantern, beam end):
// rows of characters, each character a colored square inside an <svg>.
// GadPixels.draw(root) draws the svgs inside root that have not been drawn yet.
(function () {
  "use strict";
  const q = (root, sel) => [...root.querySelectorAll(sel)].filter((el) => {
    if (el.dataset.drawn) return false;
    el.dataset.drawn = "1";
    return true;
  });
  function draw(root) {
    // Black cat in pixels (12x12): K outline, B fur, Y eyes
    const CAT = [
      "..K......K..",
      ".KBK....KBK.",
      ".KBBKKKKBBK.",
      ".KBBBBBBBBK.",
      "KBBYBBBBYBBK",
      "KBBYBBBBYBBK",
      "KBBBBKKBBBBK",
      ".KBBBBBBBBK.",
      "..KBBBBBBK..",
      ".KBBBBBBBBK.",
      "KBBBBBBBBBBK",
      "KKKKKKKKKKKK",
    ];
    const COL = { K: "#0b0706", B: "#1e1a22", Y: "#f4b85a" };
    // Door window: cat head (pointed ears), just warm glass, lighter in the center
    const WIN = [
      "KK..........KK",
      "KYK........KYK",
      "KYYK.KKKK.KYYK",
      "KYYYKYYYYKYYYK",
      "KYYYYYYYYYYYYK",
      "KYYYYYYYYYYYYK",
      "KYYYYYYYYYYYYK",
      "KYYYYYYYYYYYYK",
      "KYYYYYYYYYYYYK",
      "KYYYYYYYYYYYYK",
      ".KYYYYYYYYYYK.",
      ".KYYYYYYYYYYK.",
      "..KYYYYYYYYK..",
      "...KKKKKKKK...",
    ];
    for (const svg of q(root, "svg.win")) {
      svg.setAttribute("viewBox", "0 0 14 14");
      WIN.forEach((row, y) => [...row].forEach((c, x) => {
        if (c === ".") return;
        let fill = { K: "#120b07", W: "#3b2617" }[c];
        if (c === "Y") {
          const d = Math.hypot((x - 6.5) / 7, (y - 7.5) / 7);      // lighter in the center, like a lamp inside
          fill = d < 0.45 ? "#ffe2a8" : d < 0.75 ? "#ffd27e" : "#f4b85a";
        }
        const r = document.createElementNS("http://www.w3.org/2000/svg", "rect");
        Object.entries({ x, y, width: 1, height: 1, fill }).forEach(([k, v]) => r.setAttribute(k, v));
        svg.appendChild(r);
      }));
    }
    for (const svg of q(root, "svg.cat")) {
      svg.setAttribute("viewBox", "0 0 12 12");
      CAT.forEach((row, y) => [...row].forEach((c, x) => {
        if (c === ".") return;
        const r = document.createElementNS("http://www.w3.org/2000/svg", "rect");
        Object.entries({ x, y, width: 1, height: 1, fill: COL[c] }).forEach(([k, v]) => r.setAttribute(k, v));
        svg.appendChild(r);
      }));
    }
    // Lantern hanging from above: hook fixed to the wall above it, little chain, ring, cap that
    // widens downward, warm panes narrowing toward the bottom, with the flame in the center
    const LANTERN = [
      "...........KKKKK....",
      "...........KHHHK....",
      ".............K......",
      ".............K......",
      "............KKK.....",
      "............K.K.....",
      "............KKK.....",
      "............KHK.....",
      "...........KHRRK....",
      "..........KHRRRRK...",
      "........KKKKKKKKKKK.",
      ".........KGGGGGGGK..",
      ".........KGGGYGGGK..",
      ".........KGGYFYGGK..",
      ".........KGYFOFYGK..",
      "..........KGYOYGK...",
      "..........KGGYGGK...",
      "...........KKKKK....",
      "............KRK.....",
      ".............K......",
    ];
    const LCOL = { K: "#120b07", R: "#2b2420", H: "#4a403a", G: "#ffd27e", Y: "#ffe2a8", F: "#f6a03a", O: "#fff4d6" };
    for (const svg of q(root, "svg.lantern")) {
      svg.setAttribute("viewBox", "3 0 21 20");   // centered on the hook (column 13): it hangs straight
      LANTERN.forEach((row, y) => [...row].forEach((c, x) => {
        if (c === ".") return;
        const r = document.createElementNS("http://www.w3.org/2000/svg", "rect");
        Object.entries({ x, y, width: 1, height: 1, fill: LCOL[c] }).forEach(([k, v]) => r.setAttribute(k, v));
        svg.appendChild(r);
      }));
    }
    // End of the beam coming out of the wall toward us, seen from the front: a square of wood with the
    // tree rings, and a hook below from which the lantern chain hangs
    const BEAM_END = [
      "KKKKKKKKKK",
      "KLLLLLLLLK",
      "KLWWWWWWLK",
      "KLWLLLLWLK",
      "KLWLDDLWLK",
      "KLWLDDLWLK",
      "KLWLLLLWLK",
      "KLWWWWWWLK",
      "KLLLLLLLLK",
      "KKKKKKKKKK",
      "....KK....",
    ];
    const BCOL = { K: "#120b07", L: "#7a5634", W: "#5e3f26", D: "#4a301e" };
    for (const svg of q(root, "svg.beamend")) {
      svg.setAttribute("viewBox", "0 0 10 11");
      BEAM_END.forEach((row, y) => [...row].forEach((c, x) => {
        if (c === ".") return;
        const r = document.createElementNS("http://www.w3.org/2000/svg", "rect");
        Object.entries({ x, y, width: 1, height: 1, fill: BCOL[c] }).forEach(([k, v]) => r.setAttribute(k, v));
        svg.appendChild(r);
      }));
    }
  }
  window.GadPixels = { draw };
})();
