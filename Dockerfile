# syntax=docker/dockerfile:1
# Сборка ядра в WebAssembly и упаковка эмулятора в минимальный образ.

# --- сборка ---------------------------------------------------------------
FROM debian:bookworm-slim AS build
RUN apt-get update \
    && apt-get install -y --no-install-recommends clang lld make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY Makefile ./
COPY src ./src
RUN make wasm

# --- запуск ---------------------------------------------------------------
FROM node:20-alpine
WORKDIR /app
ENV NODE_ENV=production \
    PORT=8080 \
    HOST=0.0.0.0
COPY package.json ./
COPY scripts/serve.mjs scripts/healthcheck.mjs ./scripts/
COPY web ./web
COPY --from=build /app/web/build/emu.wasm ./web/build/emu.wasm
RUN addgroup -S app && adduser -S app -G app && chown -R app:app /app
USER app
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=5s --start-period=5s --retries=3 \
    CMD ["node", "scripts/healthcheck.mjs"]
CMD ["node", "scripts/serve.mjs", "8080"]
