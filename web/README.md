# Web dashboard

React and TypeScript dashboard for the search server: expanded and keyword search, index build controls, and light and dark themes.

## Development

Needs Node 24 or newer and pnpm (version pinned in `package.json`).

```sh
cd web
pnpm install --frozen-lockfile
pnpm dev
```

Run the backend on port 8080. The dev server proxies `/api` and `/ws` to it.

```sh
pnpm test
pnpm lint
pnpm build
```
