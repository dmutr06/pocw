.PHONY: build test clean format lint

build:
	pnpm install --frozen-lockfile
	pnpm run build

test:
	pnpm install --frozen-lockfile
	pnpm exec vitest run

format:
	pnpm install --frozen-lockfile
	pnpm run format

lint:
	pnpm install --frozen-lockfile
	pnpm run lint

clean:
	rm -rf dist
