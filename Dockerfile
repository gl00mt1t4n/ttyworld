# syntax=docker/dockerfile:1
FROM debian:bookworm-slim AS build

RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc clang lld make libssh-dev ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY Makefile ttyworld.h ttyworld.c ttyworld_codec.h ttyworld_gi.h ttyworld_styles.h \
     font_shapes.h mesh.h mesh.c ttyworld_ssh.c ./
COPY web ./web

RUN make ssh && make web/ttyworld.wasm

FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    libssh-4 openssh-client python3 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=build /src/ttyworld-ssh ./ttyworld-ssh
COPY --from=build /src/web ./web
COPY tools/serve.py ./tools/serve.py

EXPOSE 8080 2222

CMD ["sh", "-c", "mkdir -p /data && python3 tools/serve.py ${PORT:-8080} & exec ./ttyworld-ssh --port ${SSH_PORT:-2222} --key /data/ttyworld_host_ed25519_key"]
