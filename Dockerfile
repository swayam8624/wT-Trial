FROM ubuntu:24.04 AS build
ARG DEBIAN_FRONTEND=noninteractive
ARG WT_VERSION=4.11.4
RUN apt-get update && apt-get install -y --no-install-recommends build-essential cmake git ca-certificates libboost-all-dev libssl-dev libsqlite3-dev zlib1g-dev && rm -rf /var/lib/apt/lists/*
RUN git clone --depth 1 --branch ${WT_VERSION} https://github.com/emweb/wt.git /tmp/wt && cmake -S /tmp/wt -B /tmp/wt-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/wt -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF -DENABLE_HARU=OFF -DENABLE_PANGO=OFF -DENABLE_POSTGRES=OFF -DENABLE_MYSQL=OFF -DENABLE_FIREBIRD=OFF -DENABLE_MSSQLSERVER=OFF && cmake --build /tmp/wt-build -j2 && cmake --install /tmp/wt-build
WORKDIR /src
COPY . .
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/wt && cmake --build build -j2 && ctest --test-dir build --output-on-failure
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libssl3t64 libsqlite3-0 libboost-all-dev zlib1g && rm -rf /var/lib/apt/lists/* && useradd -r -u 10001 -m opsflow
COPY --from=build /opt/wt /opt/wt
COPY --from=build /src/build/opsflow /usr/local/bin/opsflow
COPY --from=build /src/public /app/public
RUN mkdir -p /app/data && chown -R opsflow:opsflow /app/data && if [ -d /opt/wt/share/Wt/resources ]; then cp -a /opt/wt/share/Wt/resources /app/public/resources; fi
ENV LD_LIBRARY_PATH=/opt/wt/lib:/opt/wt/lib64
WORKDIR /app
USER opsflow
EXPOSE 8080
CMD ["opsflow","--docroot","/app/public","--http-address","0.0.0.0","--http-port","8080"]
