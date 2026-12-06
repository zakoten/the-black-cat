// register.mjs
// Registers the bot's "/" commands on Discord. Run once (and again if the commands change).
//
// Usage (PowerShell, from the bot folder):
//   $env:DISCORD_APP_ID = "..."; $env:DISCORD_BOT_TOKEN = "..."; $env:DISCORD_GUILD_ID = "..."
//   node register.mjs
// You type the token in the terminal: it must not be saved in any file.
// With DISCORD_GUILD_ID the commands appear right away, only in your server.

const { DISCORD_APP_ID: app, DISCORD_BOT_TOKEN: token, DISCORD_GUILD_ID: guild } = process.env;
if (!app || !token) {
  console.error("Set DISCORD_APP_ID and DISCORD_BOT_TOKEN first (see the comment at the top).");
  process.exit(1);
}

const STRING = 3, INTEGER = 4, SUB = 1;
const commands = [
  { name: "link", description: "Link this Discord account to your Gad profile",
    options: [{ type: STRING, name: "code", description: "6-digit code from the web page (Profile > Link Discord)", required: true }] },
  { name: "unlink", description: "Unlink this Discord account" },
  { name: "task", description: "Plan Gad's tasks",
    options: [
      { type: SUB, name: "add", description: "Add a task",
        options: [
          { type: STRING, name: "title", description: "e.g. Drink water", required: true, max_length: 31 },
          { type: STRING, name: "when", description: 'e.g. "every day", "mon wed fri", "3/12", "3/12, 10/12"', required: true },
        ] },
      { type: SUB, name: "list", description: "Show your tasks and their numbers" },
      { type: SUB, name: "remove", description: "Remove a task",
        options: [{ type: INTEGER, name: "id", description: "Task number from /task list", required: true }] },
    ] },
  { name: "status", description: "Level, happiness and today's tasks" },
  { name: "words", description: "Add words you wrote (like steps: they give exp)",
    options: [{ type: INTEGER, name: "count", description: "How many words", required: true, min_value: 1, max_value: 99999 }] },
  { name: "gesture", description: "Send a gesture to your partner",
    options: [{ type: INTEGER, name: "type", description: "Which gesture", required: true,
      choices: ["Heart", "Miss you", "Love you", "Hug", "Good night"].map((name, value) => ({ name, value })) }] },
];

const url = guild
  ? `https://discord.com/api/v10/applications/${app}/guilds/${guild}/commands`
  : `https://discord.com/api/v10/applications/${app}/commands`;
const res = await fetch(url, {
  method: "PUT",
  headers: { "Content-Type": "application/json", Authorization: `Bot ${token}` },
  body: JSON.stringify(commands),
});
console.log(res.ok ? `OK: ${commands.length} commands registered.` : `Error ${res.status}: ${await res.text()}`);
