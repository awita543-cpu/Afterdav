# AfterDav configs server

Cloudflare Worker + D1.

1. Create a free account at cloudflare.com and install Node.js.
2. In this folder:

```
npx wrangler login
npx wrangler d1 create afterdav-configs
```

3. Paste the printed `database_id` into `wrangler.toml`.
4. Create the tables and publish:

```
npx wrangler d1 execute afterdav-configs --remote --file=schema.sql
npx wrangler deploy
```

5. Paste the printed `https://….workers.dev` URL (no trailing slash) into `SERVER_URL` in `src/configs/server.hpp` and build the mod.
