FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends cmake g++ libssl-dev make
COPY . /source
RUN cmake -S /source -B /build -DBUILD_TESTING=OFF && cmake --build /build -j"$(nproc)"

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends libssl3t64 && rm -rf /var/lib/apt/lists/* \
    && useradd --system --home /data player && install -d -o player /data
COPY --from=build /build/tt-server /usr/local/bin/tt-server
USER player
VOLUME /data
EXPOSE 3074/tcp 3074/udp
# The image has no curl; bash can open a connection by itself.
HEALTHCHECK --interval=30s --timeout=5s --start-period=10s CMD ["bash", "-c", "exec 3<>/dev/tcp/127.0.0.1/3074"]
ENTRYPOINT ["tt-server", "--data-dir", "/data"]
