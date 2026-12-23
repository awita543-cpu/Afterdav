const PAGE = 5;
const WRITES_PER_HOUR = 20;

const reply = (body, status = 200) => Response.json(body, { status });

const sha = async (text) => {
  const bytes = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
  return [...new Uint8Array(bytes)].map((b) => b.toString(16).padStart(2, "0")).join("");
};

const clean = (value, max) =>
  typeof value === "string" ? value.replace(/[\u0000-\u001f\u007f;=<>]/g, "").trim().slice(0, max) : "";

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const match = url.pathname.match(/^\/configs(?:\/(\d+))?$/);
    if (!match) return reply({ error: "not found" }, 404);
    const id = match[1] ? Number(match[1]) : null;
    const method = request.method;

    if (method === "GET" && id === null) {
      const page = Math.max(0, Math.min(10000, Math.trunc(Number(url.searchParams.get("page")) || 0)));
      const { results } = await env.DB.prepare(
        "SELECT id, name, author, data FROM configs ORDER BY updated DESC, id DESC LIMIT ? OFFSET ?"
      ).bind(PAGE + 1, page * PAGE).all();
      return reply({ items: results.slice(0, PAGE), more: results.length > PAGE });
    }

    const creating = method === "POST" && id === null;
    const changing = (method === "PUT" || method === "DELETE") && id !== null;
    if (!creating && !changing) return reply({ error: "method not allowed" }, 405);

    const token = request.headers.get("x-owner-token") || "";
    if (!/^[0-9a-f]{32}$/.test(token)) return reply({ error: "bad token" }, 401);
    const owner = await sha(token);

    const ip = await sha(request.headers.get("cf-connecting-ip") || "local");
    const now = Math.floor(Date.now() / 1000);
    await env.DB.prepare("DELETE FROM hits WHERE at < ?").bind(now - 3600).run();
    const used = await env.DB.prepare("SELECT COUNT(*) AS n FROM hits WHERE ip = ?").bind(ip).first();
    if (used.n >= WRITES_PER_HOUR) return reply({ error: "too many requests" }, 429);
    await env.DB.prepare("INSERT INTO hits (ip, at) VALUES (?, ?)").bind(ip, now).run();

    if (method === "DELETE") {
      const done = await env.DB.prepare("DELETE FROM configs WHERE id = ? AND owner = ?").bind(id, owner).run();
      return done.meta.changes ? reply({ ok: true }) : reply({ error: "not yours" }, 403);
    }

    const text = await request.text();
    if (text.length > 8000) return reply({ error: "too large" }, 413);
    let body;
    try {
      body = JSON.parse(text);
    } catch {
      return reply({ error: "bad json" }, 400);
    }
    const name = clean(body?.name, 24);
    const author = clean(body?.author, 16);
    const data = typeof body?.data === "string" ? body.data : "";
    if (!name || !author || !/^[\x20-\x7e]{3,4000}$/.test(data)) return reply({ error: "invalid config" }, 400);

    if (creating) {
      const done = await env.DB.prepare(
        "INSERT INTO configs (name, author, data, owner, updated) VALUES (?, ?, ?, ?, ?)"
      ).bind(name, author, data, owner, now).run();
      return reply({ id: done.meta.last_row_id }, 201);
    }

    const done = await env.DB.prepare(
      "UPDATE configs SET name = ?, author = ?, data = ?, updated = ? WHERE id = ? AND owner = ?"
    ).bind(name, author, data, now, id, owner).run();
    return done.meta.changes ? reply({ id }) : reply({ error: "not yours" }, 403);
  },
};
