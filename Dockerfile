# syntax=docker/dockerfile:1

FROM node:24-trixie-slim AS web-build
WORKDIR /build/web
RUN npm install --global pnpm@12.15.0
COPY web/package.json web/pnpm-lock.yaml ./
RUN pnpm install --frozen-lockfile
COPY web/ ./
RUN pnpm run build

FROM debian:trixie-slim AS cpp-build
RUN apt-get update && apt-get install -y --no-install-recommends clang make libc6-dev libstdc++-14-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
COPY vendor/ vendor/
COPY server/ server/
COPY cli/ cli/
ARG BUILD_JOBS=2
RUN make -C server -j${BUILD_JOBS} build CXX=clang++ \
    && make -C cli -j${BUILD_JOBS} build CXX=clang++

FROM debian:trixie-slim AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends libstdc++6 curl ca-certificates \
    && rm -rf /var/lib/apt/lists/* \
    && mkdir -p /app/dataset
WORKDIR /app
COPY --from=cpp-build /build/server/build/server /usr/local/bin/server
COPY --from=cpp-build /build/cli/build/search /usr/local/bin/search
COPY --from=web-build /build/web/dist/ /app/web/
ENV HOST=0.0.0.0 PORT=8080 DATASET_DIR=/app/dataset WEB_DIR=/app/web
USER 10001:10001
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=3s --start-period=10s --retries=3 \
    CMD curl --fail --silent --output /dev/null "http://127.0.0.1:${PORT}/api/health" || exit 1
ENTRYPOINT ["server"]
