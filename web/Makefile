.PHONY: build test clean

build:
	pnpm install --frozen-lockfile
	pnpm run build

test:
	pnpm install --frozen-lockfile
	pnpm exec vitest run

clean:
	rm -rf dist
